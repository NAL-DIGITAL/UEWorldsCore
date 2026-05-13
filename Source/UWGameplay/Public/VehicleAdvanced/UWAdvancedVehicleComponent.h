// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "VehicleAdvanced/UWVehiclePhysicsTypes.h"
#include "UWAdvancedVehicleComponent.generated.h"

class UUWAdvancedVehicleWheel;
class UPrimitiveComponent;
class UUWVehicleSetupAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWVehicleGearChangedDelegate, int32, NewGear);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWVehicleDriftStartedDelegate, float, DriftAngleDeg);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWVehicleDriftEndedDelegate, float, DriftScore);

/**
 * UUWAdvancedVehicleComponent — Drives the advanced (racing/sim) vehicle.
 *
 * Attach to a Pawn that has a simulating-physics root primitive component.
 * It collects all UUWAdvancedVehicleWheel children, ticks the suspension
 * traces, computes Pacejka tire forces, runs a simple engine + auto-shift
 * gearbox, and applies forces via AddForceAtLocation.
 *
 * Inputs are simple scalars; clients send them via Server RPC and the
 * component replicates them for cosmetic reasons (audio, animation).
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWAdvancedVehicleComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAdvancedVehicleComponent();

	// ========== Config ==========

	/** Optional data-asset setup (engine, gearbox, wheel layout). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	TObjectPtr<UUWVehicleSetupAsset> SetupAsset = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Engine")
	FUWEngineConfig Engine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Engine")
	FUWGearbox Gearbox;

	/** Smoothing rate (1/s) for throttle input.  Higher = snappier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Input")
	float ThrottleInterpRate = 6.0f;

	/** Maximum steering angle at the steered wheels (degrees). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Input")
	float MaxSteerAngleDeg = 35.0f;

	/** Slip angle threshold to flag a drift, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Drift")
	float DriftAngleThresholdDeg = 12.0f;

	/** Minimum forward speed before drifts can register (m/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Drift")
	float DriftMinSpeed = 8.0f;

	// ========== Live state ==========

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|State")
	float CurrentRPM = 800.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|State")
	float CurrentTorque = 0.0f;

	/** Smoothed throttle [-1, 1]. */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|State")
	float SmoothedThrottle = 0.0f;

	/** Last drift score this drift (accumulated angle * speed * time). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|State")
	float CurrentDriftScore = 0.0f;

	/** Replicated raw inputs (cosmetic). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Vehicle|State")
	float ThrottleInput = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Vehicle|State")
	float SteerInput = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Vehicle|State")
	float BrakeInput = 0.0f;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "Vehicle|State")
	bool bHandbrakeOn = false;

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "Vehicle|Events")
	FUWVehicleGearChangedDelegate OnGearChanged;

	UPROPERTY(BlueprintAssignable, Category = "Vehicle|Events")
	FUWVehicleDriftStartedDelegate OnDriftStarted;

	UPROPERTY(BlueprintAssignable, Category = "Vehicle|Events")
	FUWVehicleDriftEndedDelegate OnDriftEnded;

	// ========== API ==========

	/** Push current control inputs. Clamps to safe ranges and replicates. */
	UFUNCTION(BlueprintCallable, Category = "UW|Vehicle")
	void SetInputs(float Throttle, float Steer, float Brake, bool bHandbrake);

	/** Get current absolute drift angle in degrees (>0 even if sliding right). */
	UFUNCTION(BlueprintPure, Category = "UW|Vehicle")
	float GetCurrentDriftAngle() const { return CurrentDriftAngleDeg; }

	UFUNCTION(BlueprintPure, Category = "UW|Vehicle")
	bool IsDrifting() const { return bIsDrifting; }

	UFUNCTION(BlueprintPure, Category = "UW|Vehicle")
	int32 GetCurrentGear() const { return Gearbox.CurrentGear; }

	UFUNCTION(BlueprintPure, Category = "UW|Vehicle")
	float GetForwardSpeed() const { return ForwardSpeedMS; }

	// ========== UActorComponent ==========

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	/** Cached wheels (gathered in BeginPlay). */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UUWAdvancedVehicleWheel>> Wheels;

	/** Cached body primitive (simulating physics). */
	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> BodyComponent = nullptr;

	/** Forward speed in m/s (for HUD + drift gating). */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|State")
	float ForwardSpeedMS = 0.0f;

	/** Current absolute drift angle in degrees. */
	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|State")
	float CurrentDriftAngleDeg = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vehicle|State")
	bool bIsDrifting = false;

	/** Apply config from SetupAsset (called in BeginPlay if non-null). */
	void ApplySetupAsset();

	/** Pick up all UUWAdvancedVehicleWheel children. */
	void GatherWheels();

	/** Update engine RPM from current driven-wheel speed and gear. */
	void UpdateEngine(float DeltaTime);

	/** Decide whether to up/down-shift. */
	void UpdateAutoShift();

	/** Track drift state (slip angle + speed). */
	void UpdateDrift(float DeltaTime);
};
