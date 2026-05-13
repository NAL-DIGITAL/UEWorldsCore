// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "VehicleAdvanced/UWTireMath.h"
#include "VehicleAdvanced/UWVehiclePhysicsTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FUWPacejkaCoefficients DefaultCoefs()
	{
		FUWPacejkaCoefficients C;
		C.B = 10.0f;
		C.C = 1.9f;
		C.D = 1.0f;
		C.E = 0.97f;
		return C;
	}
}

// ============================================================================
// Pacejka longitudinal: zero slip => zero force
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedPacejkaLongZeroSlip,
	"UEWorlds.Gameplay.VehicleAdvanced.PacejkaLongZeroSlip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedPacejkaLongZeroSlip::RunTest(const FString&)
{
	const FUWPacejkaCoefficients C = DefaultCoefs();
	const float F = UUWTireMath::PacejkaLongitudinal(0.0f, 4000.0f, C);
	TestTrue(TEXT("Force at zero slip is exactly 0"), FMath::IsNearlyZero(F, 1e-3f));
	return true;
}

// ============================================================================
// Small positive slip => positive force, monotone rising up to peak (~0.1-0.2)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedPacejkaLongRising,
	"UEWorlds.Gameplay.VehicleAdvanced.PacejkaLongRising",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedPacejkaLongRising::RunTest(const FString&)
{
	const FUWPacejkaCoefficients C = DefaultCoefs();
	const float Load = 4000.0f;

	const float F1 = UUWTireMath::PacejkaLongitudinal(0.02f, Load, C);
	const float F2 = UUWTireMath::PacejkaLongitudinal(0.05f, Load, C);
	const float F3 = UUWTireMath::PacejkaLongitudinal(0.10f, Load, C);

	TestTrue(TEXT("Positive force at small positive slip"), F1 > 0.0f);
	TestTrue(TEXT("Monotone rising 0.02 -> 0.05"), F2 > F1);
	TestTrue(TEXT("Monotone rising 0.05 -> 0.10"), F3 > F2);
	return true;
}

// ============================================================================
// Peak ≈ 0.1..0.2 then descent at slip=1
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedPacejkaLongPeakAndDescent,
	"UEWorlds.Gameplay.VehicleAdvanced.PacejkaLongPeakAndDescent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedPacejkaLongPeakAndDescent::RunTest(const FString&)
{
	const FUWPacejkaCoefficients C = DefaultCoefs();
	const float Load = 4000.0f;

	// Sample the curve and find peak.
	float Peak = 0.0f;
	float PeakSlip = 0.0f;
	for (int32 i = 1; i < 30; ++i)
	{
		const float Slip = i * 0.02f; // 0.02 .. 0.58
		const float F = UUWTireMath::PacejkaLongitudinal(Slip, Load, C);
		if (F > Peak)
		{
			Peak = F;
			PeakSlip = Slip;
		}
	}
	TestTrue(TEXT("Peak slip is roughly in [0.06, 0.25]"), PeakSlip >= 0.06f && PeakSlip <= 0.25f);
	TestTrue(TEXT("Peak force is positive"), Peak > 0.0f);

	const float FAtOne = UUWTireMath::PacejkaLongitudinal(1.0f, Load, C);
	TestTrue(TEXT("Force at slip=1 is below peak (descent past peak)"), FAtOne < Peak);
	return true;
}

// ============================================================================
// Symmetry: F(-x) == -F(x) for longitudinal
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedPacejkaLongSymmetry,
	"UEWorlds.Gameplay.VehicleAdvanced.PacejkaLongSymmetry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedPacejkaLongSymmetry::RunTest(const FString&)
{
	const FUWPacejkaCoefficients C = DefaultCoefs();
	const float Load = 4000.0f;

	for (float Slip : { 0.05f, 0.1f, 0.2f, 0.5f, 1.0f })
	{
		const float Fp = UUWTireMath::PacejkaLongitudinal(+Slip, Load, C);
		const float Fn = UUWTireMath::PacejkaLongitudinal(-Slip, Load, C);
		TestTrue(*FString::Printf(TEXT("Pacejka symmetric at |s|=%.2f"), Slip),
			FMath::IsNearlyEqual(Fp, -Fn, 1e-3f));
	}
	return true;
}

// ============================================================================
// Output is always clamped to [-2*Load, 2*Load] (no NaN, no runaway)
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedPacejkaClamps,
	"UEWorlds.Gameplay.VehicleAdvanced.PacejkaClamps",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedPacejkaClamps::RunTest(const FString&)
{
	// Deliberately degenerate coefficients.
	FUWPacejkaCoefficients C;
	C.B = 1e30f;
	C.C = 1.9f;
	C.D = 100.0f;
	C.E = -50.0f;

	const float Load = 1000.0f;
	for (float Slip : { 0.0f, 0.5f, 5.0f, -10.0f, NAN, INFINITY })
	{
		const float F = UUWTireMath::PacejkaLongitudinal(Slip, Load, C);
		TestTrue(TEXT("Output is finite"), FMath::IsFinite(F));
		TestTrue(TEXT("Output within [-2L, 2L]"), F >= -2.0f * Load - 1e-3f && F <= 2.0f * Load + 1e-3f);
	}

	// Zero load => zero force.
	TestEqual(TEXT("Zero load returns 0"),
		UUWTireMath::PacejkaLongitudinal(0.1f, 0.0f, DefaultCoefs()), 0.0f);
	return true;
}

// ============================================================================
// Pacejka lateral: same general properties as longitudinal
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedPacejkaLateral,
	"UEWorlds.Gameplay.VehicleAdvanced.PacejkaLateral",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedPacejkaLateral::RunTest(const FString&)
{
	const FUWPacejkaCoefficients C = DefaultCoefs();
	const float Load = 4000.0f;

	TestTrue(TEXT("Zero angle => 0"),
		FMath::IsNearlyZero(UUWTireMath::PacejkaLateral(0.0f, Load, C), 1e-3f));
	const float Fp = UUWTireMath::PacejkaLateral(0.05f, Load, C);
	const float Fn = UUWTireMath::PacejkaLateral(-0.05f, Load, C);
	TestTrue(TEXT("Positive angle => positive force"), Fp > 0.0f);
	TestTrue(TEXT("Lateral symmetric"), FMath::IsNearlyEqual(Fp, -Fn, 1e-3f));
	return true;
}

// ============================================================================
// Slip ratio: symmetric, zero when omega*r == v
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedSlipRatioSymmetry,
	"UEWorlds.Gameplay.VehicleAdvanced.SlipRatioSymmetric",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedSlipRatioSymmetry::RunTest(const FString&)
{
	const float Radius = 0.35f; // m

	// At rolling equilibrium, slip = 0.
	const float VehVel = 20.0f; // 20 m/s ≈ 72 km/h
	const float Omega = VehVel / Radius;
	const float S0 = UUWTireMath::ComputeSlipRatio(Omega, Radius, VehVel);
	TestTrue(TEXT("Free-rolling slip ratio is ~0"), FMath::IsNearlyZero(S0, 1e-3f));

	// Positive slip (driving): omega > v / r.
	const float SDrive = UUWTireMath::ComputeSlipRatio(Omega * 1.2f, Radius, VehVel);
	TestTrue(TEXT("Driving => positive slip"), SDrive > 0.0f);

	// Braking slip: omega < v / r.
	const float SBrake = UUWTireMath::ComputeSlipRatio(Omega * 0.8f, Radius, VehVel);
	TestTrue(TEXT("Braking => negative slip"), SBrake < 0.0f);

	// Symmetry around free-rolling.
	TestTrue(TEXT("Slip-ratio +/- symmetry"), FMath::IsNearlyEqual(SDrive, -SBrake, 1e-3f));

	// Low-speed safety: doesn't divide by zero, never NaN.
	const float SLow = UUWTireMath::ComputeSlipRatio(50.0f, Radius, 0.0f);
	TestTrue(TEXT("Low-speed slip is finite"), FMath::IsFinite(SLow));
	TestTrue(TEXT("Slip ratio clamped to [-2, 2]"), SLow >= -2.0f && SLow <= 2.0f);
	return true;
}

// ============================================================================
// Slip angle: zero forward velocity along wheel forward, positive lateral
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedSlipAngle,
	"UEWorlds.Gameplay.VehicleAdvanced.SlipAngle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedSlipAngle::RunTest(const FString&)
{
	// Tire pointing along +X.  Pure forward velocity => slip angle = 0.
	const FVector Forward(1.0f, 0.0f, 0.0f);
	const float A1 = UUWTireMath::ComputeSlipAngle(FVector(10.0f, 0.0f, 0.0f), Forward);
	TestTrue(TEXT("Pure forward velocity => slip angle ~0"), FMath::IsNearlyZero(A1, 1e-3f));

	// Pure lateral velocity (along world +Y) => angle ~+pi/2.
	const float A2 = UUWTireMath::ComputeSlipAngle(FVector(0.0f, 10.0f, 0.0f), Forward);
	TestTrue(TEXT("Pure lateral velocity => |angle| ~pi/2"),
		FMath::IsNearlyEqual(FMath::Abs(A2), HALF_PI, 1e-2f));

	// Zero velocity => 0.
	const float A3 = UUWTireMath::ComputeSlipAngle(FVector::ZeroVector, Forward);
	TestTrue(TEXT("Zero velocity slip angle is 0"), FMath::IsNearlyZero(A3));
	return true;
}

// ============================================================================
// Combined-slip friction: inside circle => 1.0, outside => 1/mag <1
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedCombinedSlip,
	"UEWorlds.Gameplay.VehicleAdvanced.CombinedSlip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedCombinedSlip::RunTest(const FString&)
{
	// Inside the friction circle: full grip.
	TestEqual(TEXT("Zero slip => 1.0"),
		UUWTireMath::CombinedSlipFriction(0.0f, 0.0f), 1.0f);
	TestEqual(TEXT("Below peak => 1.0"),
		UUWTireMath::CombinedSlipFriction(0.05f, 0.05f), 1.0f);

	// Way outside the friction circle: scaled down (~0.5 magnitude).
	const float Scale = UUWTireMath::CombinedSlipFriction(0.5f, 0.5f);
	TestTrue(TEXT("Way outside friction circle => scale < 1"), Scale < 1.0f);
	TestTrue(TEXT("Scale > 0"), Scale > 0.0f);
	return true;
}

// ============================================================================
// Load: uses static when no suspension, dynamic when force > 0
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedCalculateLoad,
	"UEWorlds.Gameplay.VehicleAdvanced.CalculateLoad",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedCalculateLoad::RunTest(const FString&)
{
	// Static-only: 350 kg * 9.81 ≈ 3433.5 N.
	const float Static = UUWTireMath::CalculateLoad(350.0f, 0.0f);
	TestTrue(TEXT("Static load ≈ m*g"), FMath::IsNearlyEqual(Static, 350.0f * 9.81f, 1.0f));

	// Suspension-active overrides static.
	const float Dynamic = UUWTireMath::CalculateLoad(350.0f, 5000.0f);
	TestEqual(TEXT("Suspension force = load"), Dynamic, 5000.0f);

	// Negative mass guarded.
	const float NegMass = UUWTireMath::CalculateLoad(-100.0f, 0.0f);
	TestTrue(TEXT("Negative mass => 0"), NegMass == 0.0f);
	return true;
}

// ============================================================================
// Torque curve sampling
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVehicleAdvancedTorqueCurve,
	"UEWorlds.Gameplay.VehicleAdvanced.TorqueCurve",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FVehicleAdvancedTorqueCurve::RunTest(const FString&)
{
	// Empty curve => 1.0.
	TestEqual(TEXT("Empty curve returns 1.0"),
		UUWTireMath::SampleTorqueCurve({}, 5000.0f, 7500.0f), 1.0f);

	// Single sample => returned as-is.
	TestEqual(TEXT("Single sample"),
		UUWTireMath::SampleTorqueCurve({ 0.7f }, 5000.0f, 7500.0f), 0.7f);

	// Linear interpolation: 2 samples [0, 1] at RPM=halfMax => 0.5.
	const float Mid = UUWTireMath::SampleTorqueCurve({ 0.0f, 1.0f }, 3750.0f, 7500.0f);
	TestTrue(TEXT("Mid sample ≈ 0.5"), FMath::IsNearlyEqual(Mid, 0.5f, 1e-3f));

	// Out-of-range clamps to endpoints.
	TestEqual(TEXT("Clamp high"),
		UUWTireMath::SampleTorqueCurve({ 0.2f, 0.5f, 1.0f }, 20000.0f, 7500.0f), 1.0f);
	TestEqual(TEXT("Clamp low"),
		UUWTireMath::SampleTorqueCurve({ 0.2f, 0.5f, 1.0f }, -1000.0f, 7500.0f), 0.2f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
