// Copyright NALWorlds Team. All Rights Reserved.

#include "VehicleAdvanced/UWTireMath.h"
#include "Math/UnrealMathUtility.h"

namespace
{
	/** Generic Pacejka magic-formula evaluator.
	 *  Returns a unit-shaped value (≈ D in magnitude) before load scaling.
	 *  Guards against NaN by checking inputs / sanitising output. */
	FORCEINLINE float EvaluatePacejka(float Slip, const FUWPacejkaCoefficients& C)
	{
		if (!FMath::IsFinite(Slip))
		{
			return 0.0f;
		}

		const float B = C.B;
		const float CC = C.C;
		const float D = C.D;
		const float E = C.E;

		const float Bx = B * Slip;
		const float AtanBx = FMath::Atan(Bx);
		const float Inner = Bx - E * (Bx - AtanBx);
		const float Out = D * FMath::Sin(CC * FMath::Atan(Inner));

		// Final NaN guard (degenerate coefficients).
		if (!FMath::IsFinite(Out))
		{
			return 0.0f;
		}
		return Out;
	}
}

float UUWTireMath::PacejkaLongitudinal(float SlipRatio, float Load, const FUWPacejkaCoefficients& Coefs)
{
	if (Load <= 0.0f || !FMath::IsFinite(Load))
	{
		return 0.0f;
	}

	const float Shape = EvaluatePacejka(SlipRatio, Coefs);
	const float Force = Shape * Load;
	// Friction-circle physical limit: a tire cannot exceed ~2x load in any direction.
	return FMath::Clamp(Force, -2.0f * Load, 2.0f * Load);
}

float UUWTireMath::PacejkaLateral(float SlipAngle, float Load, const FUWPacejkaCoefficients& Coefs)
{
	if (Load <= 0.0f || !FMath::IsFinite(Load))
	{
		return 0.0f;
	}

	const float Shape = EvaluatePacejka(SlipAngle, Coefs);
	const float Force = Shape * Load;
	return FMath::Clamp(Force, -2.0f * Load, 2.0f * Load);
}

float UUWTireMath::CombinedSlipFriction(
	float SlipRatio, float SlipAngle,
	float PeakSlipRatio, float PeakSlipAngle)
{
	// Normalise both inputs against their peak-grip slip value, then treat as
	// a unit vector in the friction circle.  Magnitude > 1 means we are over
	// the friction limit and grip drops as 1/magnitude.
	const float SafePR = FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(PeakSlipRatio));
	const float SafePA = FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(PeakSlipAngle));

	const float Nx = SlipRatio / SafePR;
	const float Ny = SlipAngle / SafePA;
	const float Mag = FMath::Sqrt(Nx * Nx + Ny * Ny);

	if (Mag <= 1.0f)
	{
		return 1.0f;
	}
	return FMath::Clamp(1.0f / Mag, 0.0f, 1.0f);
}

float UUWTireMath::CalculateLoad(float MassPerWheel, float SuspensionForce)
{
	// Static load is mass * g.  Suspension force replaces / augments it.
	constexpr float GravityMS2 = 9.81f;
	const float Static = FMath::Max(0.0f, MassPerWheel) * GravityMS2;
	const float Dynamic = FMath::Max(0.0f, SuspensionForce);
	// If the suspension is currently producing force, that IS the contact load.
	// Otherwise fall back to the static share.
	return Dynamic > 0.0f ? Dynamic : Static;
}

float UUWTireMath::ComputeSlipRatio(float WheelAngularVel, float WheelRadius, float VehicleVel)
{
	// At extremely low speeds, slip ratio formula becomes singular.  Use
	// a small floor that keeps things finite.
	const float WheelLinear = WheelAngularVel * WheelRadius;
	const float Denom = FMath::Max(FMath::Abs(VehicleVel), 1.0f); // ≥1 m/s floor

	const float Ratio = (WheelLinear - VehicleVel) / Denom;
	if (!FMath::IsFinite(Ratio))
	{
		return 0.0f;
	}
	// Clamp to a sensible physical range so downstream Pacejka doesn't blow up.
	return FMath::Clamp(Ratio, -2.0f, 2.0f);
}

float UUWTireMath::ComputeSlipAngle(FVector TireVelocity, FVector TireForward)
{
	// Project velocity into the wheel local frame: forward = aligned with tire,
	// right = lateral.  Slip angle = atan2(Vy, |Vx|).
	if (!TireForward.Normalize() || TireVelocity.IsNearlyZero())
	{
		return 0.0f;
	}

	// Use world-up as a stable reference to build the wheel right axis.
	FVector Right = FVector::CrossProduct(FVector::UpVector, TireForward);
	if (!Right.Normalize())
	{
		// Tire forward is colinear with up — fall back to world Y.
		Right = FVector::RightVector;
	}

	const float Vx = FVector::DotProduct(TireVelocity, TireForward);
	const float Vy = FVector::DotProduct(TireVelocity, Right);

	const float Angle = FMath::Atan2(Vy, FMath::Max(FMath::Abs(Vx), KINDA_SMALL_NUMBER));
	if (!FMath::IsFinite(Angle))
	{
		return 0.0f;
	}
	return Angle;
}

float UUWTireMath::SampleTorqueCurve(const TArray<float>& Curve, float RPM, float MaxRPM)
{
	if (Curve.Num() == 0 || MaxRPM <= 0.0f)
	{
		return 1.0f;
	}
	if (Curve.Num() == 1)
	{
		return Curve[0];
	}

	const float Alpha = FMath::Clamp(RPM / MaxRPM, 0.0f, 1.0f);
	const float Position = Alpha * (Curve.Num() - 1);
	const int32 LowIdx = FMath::FloorToInt(Position);
	const int32 HighIdx = FMath::Min(LowIdx + 1, Curve.Num() - 1);
	const float Frac = Position - static_cast<float>(LowIdx);

	return FMath::Lerp(Curve[LowIdx], Curve[HighIdx], Frac);
}
