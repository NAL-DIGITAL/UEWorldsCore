// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "VehicleAdvanced/UWVehiclePhysicsTypes.h"
#include "UWTireMath.generated.h"

/**
 * UWTireMath — pure static helpers for tire / slip computations.
 *
 * Implements the Pacejka "Magic Formula" longitudinal and lateral curves,
 * combined-slip friction circle, slip ratio and slip angle utilities.
 *
 * All functions are deterministic, side-effect-free, and unit-test friendly.
 */
UCLASS()
class UWGAMEPLAY_API UUWTireMath : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Pacejka longitudinal force.
	 *   F = D * sin( C * atan( B*x - E * (B*x - atan(B*x)) ) )
	 *
	 * Output is scaled by Load and clamped to [-2*Load, +2*Load] for safety
	 * (the formula can produce NaN/extreme values for degenerate inputs).
	 *
	 * @param SlipRatio   Longitudinal slip in [-1, 1] (positive = traction, negative = braking).
	 * @param Load        Vertical load on the tire in N.
	 * @param Coefs       Pacejka coefficients.
	 * @return Longitudinal force in N.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Vehicle|Tire")
	static float PacejkaLongitudinal(float SlipRatio, float Load, const FUWPacejkaCoefficients& Coefs);

	/**
	 * Pacejka lateral force.
	 * Same shape with SlipAngle (radians) instead of SlipRatio.
	 *
	 * @param SlipAngle   Lateral slip angle in radians.
	 * @param Load        Vertical load on the tire in N.
	 * @param Coefs       Pacejka coefficients.
	 * @return Lateral force in N.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Vehicle|Tire")
	static float PacejkaLateral(float SlipAngle, float Load, const FUWPacejkaCoefficients& Coefs);

	/**
	 * Combined-slip friction.  Models the friction circle: when the tire is
	 * already heavily loaded laterally, longitudinal grip is reduced (and
	 * vice versa).  Returns a scaling factor in [0, 1].
	 *
	 * @param SlipRatio   Longitudinal slip [-1, 1].
	 * @param SlipAngle   Lateral slip in radians.
	 * @param PeakSlipRatio  Slip ratio where Fx peaks (≈0.15 for typical tire).
	 * @param PeakSlipAngle  Slip angle where Fy peaks (≈8 degrees ≈ 0.14 rad).
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Vehicle|Tire")
	static float CombinedSlipFriction(
		float SlipRatio, float SlipAngle,
		float PeakSlipRatio = 0.15f, float PeakSlipAngle = 0.14f);

	/**
	 * Compute vertical load supported by a wheel.
	 *
	 * @param MassPerWheel    Static mass share at this corner (kg).
	 * @param SuspensionForce Current spring + damper force (N).  Pass 0 to use static-only.
	 * @return Vertical load in N.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Vehicle|Tire")
	static float CalculateLoad(float MassPerWheel, float SuspensionForce);

	/**
	 * Slip ratio = (omega*r - V) / max(|V|, epsilon).
	 *
	 * @param WheelAngularVel   Wheel spin in rad/s.
	 * @param WheelRadius       Wheel radius in m.
	 * @param VehicleVel        Vehicle longitudinal velocity in m/s.
	 * @return Slip ratio (typically -1..1; can exceed at low speeds).
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Vehicle|Tire")
	static float ComputeSlipRatio(float WheelAngularVel, float WheelRadius, float VehicleVel);

	/**
	 * Slip angle = atan2(lateral velocity, |longitudinal velocity|).
	 *
	 * @param TireVelocity   Velocity of the contact patch in world space.
	 * @param TireForward    Wheel-aligned forward vector (already steered).
	 * @return Slip angle in radians.  Sign convention: positive = sliding right
	 *         relative to tire forward.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Vehicle|Tire")
	static float ComputeSlipAngle(FVector TireVelocity, FVector TireForward);

	/**
	 * Sample an RPM torque curve.  Curve is treated as evenly spaced samples
	 * across [0, MaxRPM].  Out-of-range RPM clamps to endpoints.  Empty curve
	 * returns 1.0 (flat).
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Vehicle|Tire")
	static float SampleTorqueCurve(const TArray<float>& Curve, float RPM, float MaxRPM);
};
