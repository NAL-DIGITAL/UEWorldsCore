// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Flight/UWFlightTypes.h"
#include "UWFlightComponent.generated.h"

class UPrimitiveComponent;

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFlightStallChanged, bool, bIsStalled);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFlightBoostChanged, bool, bIsBoosting);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFlightModeChanged, EUWFlightMode, NewMode);

/**
 * UUWFlightComponent — 6-DoF (degrees of freedom) flight controller for any
 * APawn with a physics-simulating PrimitiveComponent at its root (typically
 * a UStaticMeshComponent).
 *
 * Complements UUWGlideComponent (gravity-reduced character paragliding) by
 * providing full thrust + pitch/yaw/roll + lift/drag/stall behaviour suitable
 * for planes, spacecraft, and hover/VTOL vehicles. Behaviour is driven by
 * EUWFlightMode plus FUWFlightConfig.
 *
 * Replication:
 *   * State is replicated with OnRep notification — clients see velocity,
 *     throttle, stall/boost flags.
 *   * Inputs (throttle / yaw / pitch / roll / boost) are sent as Server RPCs
 *     when the owning client is autonomous-proxy; standalone games short-
 *     circuit directly to authority.
 *
 * Authoritative physics integration runs on the server. Clients perform a
 * cheap local prediction of throttle ramp & angular velocity for visual
 * smoothness but the canonical state comes from the OnRep_State callback.
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWFlightComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWFlightComponent();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ===== Configuration =====

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config")
	FUWFlightConfig Config;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config")
	EUWFlightMode Mode = EUWFlightMode::Atmospheric;

	/**
	 * If true, the component will look for the owning Pawn's root component
	 * automatically. Disable + call SetTargetPrimitive() to drive a specific
	 * physics body (e.g. for multi-body airframes).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config")
	bool bAutoBindRootPrimitive = true;

	/** World gravity scalar applied when LiftCoefficient is too low to support weight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float GravityAcceleration = 980.0f; // cm/s² ≈ 9.8 m/s²

	// ===== State (replicated) =====

	UPROPERTY(ReplicatedUsing = OnRep_State, BlueprintReadOnly, Category = "UW|Flight|State")
	FUWFlightState State;

	// ===== Player input (client → server) =====

	/** TargetThrottle in 0..MaxThrottle. ThrottleAccel ramps toward it. */
	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void SetThrottle(float NewThrottle);

	/** Normalized -1..1 yaw input. Translates to MaxYawRate × value deg/s. */
	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void SetYaw(float YawInput);

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void SetPitch(float PitchInput);

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void SetRoll(float RollInput);

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void EngageBoost();

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Input")
	void DisengageBoost();

	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Mode")
	void SetFlightMode(EUWFlightMode NewMode);

	/** Override the physics primitive the component drives. */
	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Setup")
	void SetTargetPrimitive(UPrimitiveComponent* InPrimitive);

	// ===== Queries =====

	/** Angle (deg) between forward vector and velocity vector. 0 when stationary. */
	UFUNCTION(BlueprintPure, Category = "UW|Flight|Query")
	float GetAngleOfAttack() const;

	UFUNCTION(BlueprintPure, Category = "UW|Flight|Query")
	bool IsStalled() const { return State.bIsStalled; }

	UFUNCTION(BlueprintPure, Category = "UW|Flight|Query")
	bool IsBoosting() const { return State.bIsBoosting; }

	UFUNCTION(BlueprintPure, Category = "UW|Flight|Query")
	float GetCurrentSpeed() const { return State.CurrentVelocity.Size(); }

	UFUNCTION(BlueprintPure, Category = "UW|Flight|Query")
	UPrimitiveComponent* GetTargetPrimitive() const { return TargetPrimitive.Get(); }

	/**
	 * Trace forward by distance; returns hit info. Used by autopilot to avoid
	 * obstacles. Defaults to the configured TraceDistance.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Flight|Query")
	bool TraceForCollision(float Distance, FHitResult& OutHit) const;

	// ===== Events =====

	UPROPERTY(BlueprintAssignable, Category = "UW|Flight|Events")
	FUWFlightStallChanged OnStallEntered;

	UPROPERTY(BlueprintAssignable, Category = "UW|Flight|Events")
	FUWFlightStallChanged OnStallExited;

	UPROPERTY(BlueprintAssignable, Category = "UW|Flight|Events")
	FUWFlightBoostChanged OnBoostEngaged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Flight|Events")
	FUWFlightBoostChanged OnBoostDisengaged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Flight|Events")
	FUWFlightModeChanged OnFlightModeChanged;

protected:
	// ========== Server RPCs ==========

	UFUNCTION(Server, Reliable) void Server_SetThrottle(float NewThrottle);
	UFUNCTION(Server, Reliable) void Server_SetYaw(float YawInput);
	UFUNCTION(Server, Reliable) void Server_SetPitch(float PitchInput);
	UFUNCTION(Server, Reliable) void Server_SetRoll(float RollInput);
	UFUNCTION(Server, Reliable) void Server_SetBoost(bool bEnable);
	UFUNCTION(Server, Reliable) void Server_SetFlightMode(EUWFlightMode NewMode);

	UFUNCTION()
	void OnRep_State();

private:
	// Input intents (authority-side after RPC; client-side for immediate prediction).
	float TargetThrottle = 0.0f;
	float YawIntent = 0.0f;
	float PitchIntent = 0.0f;
	float RollIntent = 0.0f;

	UPROPERTY()
	TWeakObjectPtr<UPrimitiveComponent> TargetPrimitive;

	// Maximum trace distance for TraceForCollision default.
	UPROPERTY(EditAnywhere, Category = "UW|Flight|Config", meta = (ClampMin = "0.0"))
	float DefaultTraceDistance = 5000.0f;

	// ===== Step functions called from TickComponent =====

	/** Ramps CurrentThrottle toward TargetThrottle by ThrottleAccel * dt. */
	void IntegrateThrottle(float DeltaTime);

	/** Applies linear thrust along the pawn's forward vector. */
	void ApplyThrust();

	/** Maps yaw/pitch/roll intents to angular velocity, applies torque. */
	void ApplyRotationalInputs(float DeltaTime);

	/** Computes lift opposing gravity + drag opposing motion. */
	void ApplyAerodynamics(float DeltaTime);

	/** Hover mode: vertical thrust counters gravity, throttle drives horizontal. */
	void ApplyHover(float DeltaTime);

	/** Updates bIsStalled flag based on current AoA. */
	void UpdateStallState();

	/** Refreshes State.CurrentVelocity/AngularVelocity/Altitude from physics. */
	void RefreshStateFromPhysics();

	/** Resolve target primitive if not yet bound. */
	void EnsureTargetPrimitive();

	/** Internal stall/boost setters that broadcast their delegates exactly once. */
	void SetStalled(bool bNewStalled);
	void SetBoosting(bool bNewBoosting);

	// Authority check helper.
	bool HasAuthority() const;
};
