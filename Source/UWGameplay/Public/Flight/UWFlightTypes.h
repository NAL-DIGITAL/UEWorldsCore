// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWFlightTypes.generated.h"

/**
 * Operating regime of the flight component.
 *
 *   Atmospheric — gravity + lift + drag + stall behaviour. Suitable for
 *                 planes, helicopters with forward speed, gliders.
 *   Space       — no lift, minimal drag. Pure 6-DoF thruster simulation.
 *                 Linear damping is governed by Config.Drag (typically near 0).
 *   Hover       — gravity counter-acted by a vertical thrust, throttle drives
 *                 horizontal motion. Used for VTOL / quad-copter feel.
 */
UENUM(BlueprintType)
enum class EUWFlightMode : uint8
{
	Atmospheric  UMETA(DisplayName = "Atmospheric"),
	Space        UMETA(DisplayName = "Space"),
	Hover        UMETA(DisplayName = "Hover"),
};

/**
 * Static tunable parameters of a single flight component. Authored on the
 * component or on a parent data-asset and passed in by Blueprint.
 *
 * Units:
 *   * Rates are in degrees/second.
 *   * Throttle is a normalized 0..MaxThrottle scalar (interpreted as
 *     "thrust intent"); actual force = Throttle * ThrustToForceScalar at
 *     run-time, applied along the pawn's forward vector.
 *   * Drag is a linear damping coefficient applied per second.
 *   * AtmosphericDensityFactor multiplies effective lift/drag per axis to
 *     model anisotropic media (e.g. denser fluid vertically).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWFlightConfig
{
	GENERATED_BODY()

	// ===== Throttle / thrust =====

	/** Maximum throttle scalar (clamped). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float MaxThrottle = 100.0f;

	/** How fast the throttle ramps toward the target throttle (per second). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float ThrottleAccel = 50.0f;

	/**
	 * Newtons of thrust produced per unit of throttle. Default is tuned so
	 * that "100 throttle" on a 1000 kg craft accelerates at ~10 m/s². Tune
	 * per-craft.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float ThrustToForceScalar = 100.0f;

	/** Multiplier applied to thrust while boost is engaged. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "1.0"))
	float BoostMultiplier = 2.0f;

	// ===== Rotation =====

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float MaxYawRate = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float MaxPitchRate = 90.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float MaxRollRate = 180.0f;

	/** Torque produced per unit of normalized input (0..1). Newton·cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float RotationTorqueScalar = 200000.0f;

	// ===== Aerodynamics =====

	/** Linear velocity damping per second (1.0 = full stop in 1s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float Drag = 0.5f;

	/**
	 * 0 = no lift (space).
	 * >0 = subtract lift = LiftCoefficient * speed² * cos(AoA) from gravity.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float LiftCoefficient = 0.0f;

	/** Angle of attack (deg) beyond which the craft enters stall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float StallAngle = 25.0f;

	/** Per-axis multiplier on aerodynamic forces. Defaults to isotropic. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config")
	FVector AtmosphericDensityFactor = FVector(1.0f, 1.0f, 1.0f);
};

/**
 * Runtime, replicable state of one flight component. Use SaveGame=false
 * markers if persisted via custom save paths.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWFlightState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|Flight|State")
	float CurrentThrottle = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Flight|State")
	FVector CurrentVelocity = FVector::ZeroVector;

	/** Angular velocity in degrees/second around component-local axes. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Flight|State")
	FVector CurrentAngularVelocity = FVector::ZeroVector;

	/** Altitude above world origin (cm). Optionally above-ground via trace. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Flight|State")
	float CurrentAltitude = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Flight|State")
	bool bIsStalled = false;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Flight|State")
	bool bIsBoosting = false;
};
