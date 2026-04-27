// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWPlatform.generated.h"

UENUM(BlueprintType)
enum class EUWPlatformMode : uint8
{
	/** Moves between waypoints continuously */
	Loop,
	/** Moves to end, then reverses */
	PingPong,
	/** Moves once and stops */
	OneShot,
	/** Waits for trigger to move */
	Triggered,
	/** Follows spline path */
	Spline
};

UENUM(BlueprintType)
enum class EUWPlatformState : uint8
{
	Idle,
	Moving,
	Waiting,
	Stopped
};

USTRUCT(BlueprintType)
struct FUWPlatformWaypoint
{
	GENERATED_BODY()

	/** World location of waypoint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (MakeEditWidget = true))
	FVector Location = FVector::ZeroVector;

	/** Rotation at waypoint (optional) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FRotator Rotation = FRotator::ZeroRotator;

	/** Wait time at this waypoint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float WaitTime = 0.0f;

	/** Speed to reach this waypoint (0 = use default) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float SpeedOverride = 0.0f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPlatformWaypointReachedDelegate, AUWPlatform*, Platform, int32, WaypointIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPlatformPassengerChangedDelegate, AUWPlatform*, Platform);

/**
 * UWPlatform - Moving platform primitive.
 * Supports waypoints, splines, and various movement modes.
 * Carries passengers (players, objects) along with it.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWPlatform : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWPlatform();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Platform mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PlatformMesh;

	// ========== Movement Settings ==========

	/** Movement mode */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Movement")
	EUWPlatformMode MovementMode = EUWPlatformMode::PingPong;

	/** Movement speed (units per second) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Movement", meta = (ClampMin = "1.0"))
	float MoveSpeed = 200.0f;

	/** If true, rotates to face movement direction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Movement")
	bool bRotateToMovement = false;

	/** Rotation interpolation speed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Movement", meta = (EditCondition = "bRotateToMovement", ClampMin = "0.1"))
	float RotationSpeed = 2.0f;

	/** If true, uses smooth interpolation */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Movement")
	bool bSmoothMovement = true;

	/** Acceleration when starting/stopping */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Movement", meta = (EditCondition = "bSmoothMovement", ClampMin = "0.1"))
	float Acceleration = 100.0f;

	// ========== Waypoints ==========

	/** List of waypoints (for non-Spline modes) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Waypoints", meta = (EditCondition = "MovementMode != EUWPlatformMode::Spline"))
	TArray<FUWPlatformWaypoint> Waypoints;

	/** Spline component for Spline mode */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class USplineComponent> SplinePath;

	// ========== Trigger Settings ==========

	/** For Triggered mode: start moving when activated */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Trigger", meta = (EditCondition = "MovementMode == EUWPlatformMode::Triggered"))
	bool bStartOnActivate = true;

	/** For Triggered mode: return to start when deactivated */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Trigger", meta = (EditCondition = "MovementMode == EUWPlatformMode::Triggered"))
	bool bReturnOnDeactivate = true;

	// ========== Passenger Settings ==========

	/** If true, carries actors standing on platform */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Passengers")
	bool bCarryPassengers = true;

	/** Maximum passengers (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Platform|Passengers", meta = (EditCondition = "bCarryPassengers", ClampMin = "0"))
	int32 MaxPassengers = 0;

	// ========== State ==========

	/** Current platform state */
	UPROPERTY(BlueprintReadOnly, Category = "UW Platform|State")
	EUWPlatformState PlatformState = EUWPlatformState::Idle;

	/** Current waypoint index */
	UPROPERTY(BlueprintReadOnly, Category = "UW Platform|State")
	int32 CurrentWaypointIndex = 0;

	/** Get current passengers */
	UFUNCTION(BlueprintPure, Category = "UW Platform|State")
	TArray<AActor*> GetPassengers() const;

	/** Get passenger count */
	UFUNCTION(BlueprintPure, Category = "UW Platform|State")
	int32 GetPassengerCount() const { return Passengers.Num(); }

	// ========== Events ==========

	/** Called when waypoint is reached */
	UPROPERTY(BlueprintAssignable, Category = "UW Platform|Events")
	FUWPlatformWaypointReachedDelegate OnWaypointReached;

	/** Called when passenger boards/leaves */
	UPROPERTY(BlueprintAssignable, Category = "UW Platform|Events")
	FUWPlatformPassengerChangedDelegate OnPassengerChanged;

	// ========== Control ==========

	/** Start platform movement */
	UFUNCTION(BlueprintCallable, Category = "UW Platform|Control")
	void StartMoving();

	/** Stop platform movement */
	UFUNCTION(BlueprintCallable, Category = "UW Platform|Control")
	void StopMoving();

	/** Move to specific waypoint */
	UFUNCTION(BlueprintCallable, Category = "UW Platform|Control")
	void MoveToWaypoint(int32 WaypointIndex);

	/** Reverse direction */
	UFUNCTION(BlueprintCallable, Category = "UW Platform|Control")
	void Reverse();

	// ========== Signal System ==========

	/** Respond to incoming signals from connected primitives.
	 *  Default behavior: Start/Stop movement based on signal value. */
	virtual void ReceiveSignal(AUWPrimitive* Source, FName SignalName, const FUWSignalPayload& Payload) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event for waypoint reached */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Platform|Events", meta = (DisplayName = "On Waypoint Reached"))
	void K2_OnWaypointReached(int32 WaypointIndex);

	/** Handle activation (from UWPrimitive) */
	virtual void Activate() override;

	/** Handle deactivation (from UWPrimitive) */
	virtual void Deactivate() override;

private:
	/** Current passengers */
	TArray<TWeakObjectPtr<AActor>> Passengers;

	/** Current velocity for smooth movement */
	float CurrentSpeed = 0.0f;

	/** Movement direction (1 or -1 for PingPong) */
	int32 MoveDirection = 1;

	/** Time waiting at current waypoint */
	float WaitTimer = 0.0f;

	/** Previous location (for passenger movement) */
	FVector PreviousLocation;

	/** Transform captured at BeginPlay, used to convert waypoints from local to world space */
	FTransform InitialTransform;

	/** Progress along spline (for Spline mode) */
	float SplineProgress = 0.0f;

	/** Update movement for waypoint modes */
	void UpdateWaypointMovement(float DeltaTime);

	/** Update movement for spline mode */
	void UpdateSplineMovement(float DeltaTime);

	/** Move passengers with platform */
	void UpdatePassengers(const FVector& DeltaMove);

	/** Add passenger to list */
	void AddPassenger(AActor* Passenger);

	/** Remove passenger from list */
	void RemovePassenger(AActor* Passenger);

	/** Get world location of waypoint */
	FVector GetWaypointWorldLocation(int32 Index) const;
};
