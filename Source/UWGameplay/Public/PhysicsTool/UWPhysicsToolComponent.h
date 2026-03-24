// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PhysicsTool/UWPhysicsToolTypes.h"
#include "UWPhysicsToolComponent.generated.h"

class UPhysicsHandleComponent;
class AUWPhysicsConstraint;
class AUWRope;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPhysicsToolModeChanged, EUWPhysicsToolMode, NewMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPhysicsToolGrabbed, AActor*, GrabbedActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPhysicsToolReleased, AActor*, ReleasedActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPhysicsToolWeldCreated, AActor*, ActorA, AActor*, ActorB);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPhysicsToolRopeCreated, AActor*, AnchorA, AActor*, AnchorB);

/**
 * UWPhysicsToolComponent - Garry's Mod style physics manipulation tool.
 *
 * Attach to a character to enable physics object interaction:
 * - Grab: pick up and move physics actors with a physics handle
 * - Weld: fuse two actors with a fixed UWPhysicsConstraint
 * - Rope: connect two actors/points with a UWRope
 * - Thruster: apply continuous force to physics actors
 * - Remove: destroy constraints and ropes under the cursor
 * - Freeze: toggle physics simulation on/off
 *
 * All mutations go through Server RPCs for multiplayer safety.
 * Creation limits (MaxWelds, MaxRopes) prevent performance abuse.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWPhysicsToolComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWPhysicsToolComponent();

	// ========== Configuration ==========

	/** Tool configuration */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Physics Tool|Config")
	FUWPhysicsToolConfig Config;

	// ========== State ==========

	/** Current operating mode */
	UPROPERTY(BlueprintReadOnly, Category = "UW Physics Tool|State", ReplicatedUsing = OnRep_CurrentMode)
	EUWPhysicsToolMode CurrentMode = EUWPhysicsToolMode::Grab;

	/** Whether an object is currently being held */
	UPROPERTY(BlueprintReadOnly, Category = "UW Physics Tool|State", Replicated)
	bool bIsGrabbing = false;

	// ========== Mode Switching ==========

	/** Set the active tool mode */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Mode")
	void SetMode(EUWPhysicsToolMode NewMode);

	/** Get the active tool mode */
	UFUNCTION(BlueprintPure, Category = "UW Physics Tool|Mode")
	EUWPhysicsToolMode GetMode() const { return CurrentMode; }

	/** Cycle to the next tool mode */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Mode")
	void CycleMode();

	// ========== Actions ==========

	/** Primary action — grab, select weld target, place rope anchor, apply thruster, remove, freeze */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Actions")
	void PrimaryAction();

	/** Secondary action — rotate grabbed object, cancel weld selection, undo last creation */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Actions")
	void SecondaryAction();

	/** Release action — drop grabbed object */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Actions")
	void ReleaseAction();

	// ========== Grab ==========

	/** Attempt to grab the actor. Returns true if successful. */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Grab")
	bool TryGrab(AActor* Target);

	/** Smooth-follow the cursor while holding an object */
	void UpdateGrab(float DeltaTime);

	/** Drop the currently held object */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Grab")
	void ReleaseGrab();

	/** Rotate the currently grabbed object by a delta */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Grab")
	void RotateGrabbed(FRotator Delta);

	/** Get the currently grabbed actor (may be null) */
	UFUNCTION(BlueprintPure, Category = "UW Physics Tool|Grab")
	AActor* GetGrabbedActor() const;

	// ========== Utility ==========

	/** Perform a line trace from the camera center to find a physics-enabled actor */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Utility")
	bool TraceForPhysicsActor(FHitResult& OutHit) const;

	/** Check if the tool can be used (Creator mode requirement, etc.) */
	UFUNCTION(BlueprintPure, Category = "UW Physics Tool|Utility")
	bool CanUse() const;

	/** Destroy all welds and ropes created by this player */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Utility")
	void ClearAllCreations();

	/** Destroy the most recently created weld or rope */
	UFUNCTION(BlueprintCallable, Category = "UW Physics Tool|Utility")
	void UndoLast();

	/** Get the number of active welds */
	UFUNCTION(BlueprintPure, Category = "UW Physics Tool|Utility")
	int32 GetActiveWeldCount() const;

	/** Get the number of active ropes */
	UFUNCTION(BlueprintPure, Category = "UW Physics Tool|Utility")
	int32 GetActiveRopeCount() const;

	// ========== Events ==========

	/** Fired when the tool mode changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Physics Tool|Events")
	FUWPhysicsToolModeChanged OnModeChanged;

	/** Fired when an object is grabbed */
	UPROPERTY(BlueprintAssignable, Category = "UW Physics Tool|Events")
	FUWPhysicsToolGrabbed OnObjectGrabbed;

	/** Fired when an object is released */
	UPROPERTY(BlueprintAssignable, Category = "UW Physics Tool|Events")
	FUWPhysicsToolReleased OnObjectReleased;

	/** Fired when a weld is created between two actors */
	UPROPERTY(BlueprintAssignable, Category = "UW Physics Tool|Events")
	FUWPhysicsToolWeldCreated OnWeldCreated;

	/** Fired when a rope is created between two anchors */
	UPROPERTY(BlueprintAssignable, Category = "UW Physics Tool|Events")
	FUWPhysicsToolRopeCreated OnRopeCreated;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ========== Server RPCs ==========

	/** Server: set tool mode */
	UFUNCTION(Server, Reliable)
	void Server_SetMode(EUWPhysicsToolMode NewMode);

	/** Server: primary action at a hit location */
	UFUNCTION(Server, Reliable)
	void Server_PrimaryAction(FVector HitLocation, FVector HitNormal, AActor* HitActor);

	/** Server: secondary action */
	UFUNCTION(Server, Reliable)
	void Server_SecondaryAction(FRotator RotationDelta);

	/** Server: release the grabbed object */
	UFUNCTION(Server, Reliable)
	void Server_ReleaseAction();

	/** Server: clear all creations */
	UFUNCTION(Server, Reliable)
	void Server_ClearAll();

	// ========== Rep Notifies ==========

	UFUNCTION()
	void OnRep_CurrentMode();

private:
	// ========== Internal State ==========

	/** Physics handle for smooth grab following */
	UPROPERTY()
	TObjectPtr<UPhysicsHandleComponent> PhysicsHandle;

	/** Currently grabbed actor */
	TWeakObjectPtr<AActor> GrabbedActor;

	/** All welds created by this player */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> CreatedWelds;

	/** All ropes created by this player */
	UPROPERTY()
	TArray<TWeakObjectPtr<AActor>> CreatedRopes;

	/** Ordered history of all creations for undo (welds and ropes interleaved) */
	TArray<TWeakObjectPtr<AActor>> CreationHistory;

	/** First target selected for two-step operations (Weld, Rope) */
	TWeakObjectPtr<AActor> PendingFirstTarget;

	/** World-space hit location of the first target (for rope anchor) */
	FVector PendingFirstHitLocation = FVector::ZeroVector;

	/** Actor currently receiving thruster force */
	TWeakObjectPtr<AActor> ThrusterTarget;

	/** Direction of thruster force (surface normal at hit point) */
	FVector ThrusterDirection = FVector::ZeroVector;

	// ========== Internal Methods ==========

	/** Get the camera location and forward direction from the owning player */
	bool GetCameraView(FVector& OutLocation, FVector& OutDirection) const;

	/** Calculate the target hold location for the grabbed object */
	FVector GetGrabTargetLocation() const;

	/** Execute Grab mode primary action on the server */
	void ExecuteGrab(AActor* HitActor, const FVector& HitLocation);

	/** Execute Weld mode primary action on the server */
	void ExecuteWeld(AActor* HitActor, const FVector& HitLocation);

	/** Execute Rope mode primary action on the server */
	void ExecuteRope(AActor* HitActor, const FVector& HitLocation);

	/** Execute Thruster mode primary action on the server */
	void ExecuteThruster(AActor* HitActor, const FVector& HitLocation, const FVector& HitNormal);

	/** Execute Remove mode primary action on the server */
	void ExecuteRemove(AActor* HitActor);

	/** Execute Freeze mode primary action on the server */
	void ExecuteFreeze(AActor* HitActor);

	/** Spawn a UWPhysicsConstraint (Fixed type) between two actors */
	AActor* SpawnWeldConstraint(AActor* ActorA, AActor* ActorB);

	/** Spawn a UWRope between two points/actors */
	AActor* SpawnRope(AActor* StartActor, const FVector& StartPoint, AActor* EndActor, const FVector& EndPoint);

	/** Purge destroyed entries from weld/rope tracking arrays */
	void CleanupDestroyedCreations();

	/** Check if the hit actor has a physics-simulating root component */
	bool IsPhysicsActor(AActor* Actor) const;

	/** Find a UWPhysicsConstraint or UWRope connected to the target actor */
	AActor* FindConstraintOrRopeOnActor(AActor* Target) const;
};
