// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWVehiclePhysicsTypes.generated.h"

/**
 * UWVehiclePhysicsTypes — Shared USTRUCTs for the advanced vehicle physics
 * system (Pacejka tires, suspension, engine, gearbox, wheel state).
 *
 * NOTE: This is an additive module that lives alongside (but does not modify)
 * AUWVehicleBase / UUWVehicleHealthComponent.  It is intended for racing and
 * simulation gameplay scenarios that need slip-curve based tire forces.
 */

// ============================================================================
// Pacejka "Magic Formula" coefficients
// ============================================================================

/**
 * Stiffness/shape/peak/curvature coefficients for the Pacejka magic formula.
 *
 *   F = D * sin( C * atan( B*x - E * (B*x - atan(B*x)) ) )
 *
 * Defaults approximate a generic passenger-car tire.  Tune per-tire for
 * sport/drift/offroad presets.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWPacejkaCoefficients
{
	GENERATED_BODY()

	/** B — stiffness factor.  Higher = sharper rise to peak. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pacejka")
	float B = 10.0f;

	/** C — shape factor (≈1.65 lateral, ≈1.9 longitudinal for typical road tires). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pacejka")
	float C = 1.9f;

	/** D — peak factor (multiplied by Load * Friction to compute peak force). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pacejka")
	float D = 1.0f;

	/** E — curvature factor.  Controls falloff past the peak. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pacejka")
	float E = 0.97f;
};

// ============================================================================
// Tire model
// ============================================================================

USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWTireModel
{
	GENERATED_BODY()

	/** Longitudinal (drive/brake) slip curve coefficients. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire")
	FUWPacejkaCoefficients LongCoefs;

	/** Lateral (cornering) slip curve coefficients. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire")
	FUWPacejkaCoefficients LatCoefs;

	/** Reference vertical load in Newtons.  Curves scale with Load / NominalLoad. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "1.0"))
	float NominalLoad = 4000.0f;

	/** Surface friction coefficient (1 = dry asphalt, 0.6 = wet, 0.2 = ice). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tire", meta = (ClampMin = "0.01"))
	float Friction = 1.0f;
};

// ============================================================================
// Suspension config (raycast-based, MacPherson-style)
// ============================================================================

USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWSuspensionConfig
{
	GENERATED_BODY()

	/** Spring stiffness in N/m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension")
	float SpringStrength = 50000.0f;

	/** Damping coefficient in N*s/m. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension")
	float DampingForce = 4000.0f;

	/** Rest length in cm (length when no load applied). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension")
	float RestLength = 30.0f;

	/** Max extension length in cm (used as trace distance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension")
	float MaxLength = 50.0f;

	/** Minimum compressed length in cm (stops bottoming out). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Suspension")
	float MinLength = 10.0f;
};

// ============================================================================
// Per-wheel runtime state (updated each tick)
// ============================================================================

USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWWheelState
{
	GENERATED_BODY()

	/** Wheel mount point in vehicle local space (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	FVector LocalOffset = FVector::ZeroVector;

	/** Current compressed length of suspension in cm. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wheel")
	float CurrentLength = 30.0f;

	/** Wheel spin in rad/s. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wheel")
	float AngularVel = 0.0f;

	/** Cached longitudinal slip ratio from the last tick. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wheel")
	float LastSlipRatio = 0.0f;

	/** Cached lateral slip angle (radians) from the last tick. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wheel")
	float LastSlipAngle = 0.0f;

	/** True if the wheel found ground last trace. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Wheel")
	bool bGrounded = false;
};

// ============================================================================
// Engine torque curve
// ============================================================================

USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWEngineConfig
{
	GENERATED_BODY()

	/** Peak crank torque in N*m.  Multiplied by the torque curve sample. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine")
	float MaxTorque = 400.0f;

	/** Engine RPM redline. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine")
	float MaxRPM = 7500.0f;

	/** Idle RPM (engine will not stall below this). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine")
	float IdleRPM = 800.0f;

	/**
	 * Normalised torque curve (0..1) sampled across the RPM range.
	 * Empty → flat curve = 1.0 at all RPMs.
	 * 8 samples is a reasonable default (one per ~1000 RPM up to 8k).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Engine")
	TArray<float> TorqueCurve;
};

// ============================================================================
// Gearbox
// ============================================================================

USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWGearbox
{
	GENERATED_BODY()

	/**
	 * Gear ratios.  Index 0 = reverse, index 1 = neutral, 2+ = forward gears.
	 * Default = 1 reverse, neutral, 6 forward.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gearbox")
	TArray<float> GearRatios = { -3.5f, 0.0f, 3.0f, 2.0f, 1.4f, 1.0f, 0.8f, 0.6f };

	/** Final drive ratio (differential). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gearbox")
	float FinalDriveRatio = 3.7f;

	/** Current gear index into GearRatios.  Default = neutral. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Gearbox")
	int32 CurrentGear = 1;
};

// ============================================================================
// Wheel setup entry (used by UWVehicleSetupAsset)
// ============================================================================

USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWWheelSetup
{
	GENERATED_BODY()

	/** Mount point in vehicle local space (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	FVector LocalOffset = FVector::ZeroVector;

	/** Wheel radius in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel", meta = (ClampMin = "1.0"))
	float WheelRadius = 35.0f;

	/** Tire model coefficients. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	FUWTireModel TireModel;

	/** Suspension config. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	FUWSuspensionConfig Suspension;

	/** Drives the wheel (receives engine torque). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	bool bIsDrive = true;

	/** Steers (responds to steering input). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	bool bIsSteering = false;

	/** Affected by handbrake. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Wheel")
	bool bIsHandbrake = false;
};
