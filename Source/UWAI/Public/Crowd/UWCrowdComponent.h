// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWCrowdComponent.generated.h"

class UUWFormationComponent;
class UUWCrowdSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCrowdSelectedDelegate, AActor*, Owner);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCrowdDeselectedDelegate, AActor*, Owner);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCrowdGoalReachedDelegate, const FVector&, Goal);

/**
 * UWCrowdComponent — Per-NPC crowd-managed locomotion adapter.
 *
 * Owner pawn becomes a participant in the world UWCrowdSubsystem and is
 * driven by DetourCrowd (UCrowdManager from AIModule) when possible. If
 * the engine crowd manager is unavailable, falls back to
 * UNavigationSystemV1::SimpleMoveToActor / SimpleMoveToLocation, and finally
 * to a Boids-style force accumulation done by UWCrowdSubsystem.
 *
 * Server-authoritative: SetCrowdGoal must be called on the authority. The
 * bSelected flag is replicated so client HUDs can mirror RTS selection state.
 *
 * Formation slot assignment is driven externally by UUWFormationComponent —
 * this component just remembers the slot and reports back to its owning
 * formation when the slot location is reached.
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWCrowdComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWCrowdComponent();

	// ===== UActorComponent =====
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ===== Crowd movement =====

	/**
	 * Set the destination goal for this unit. Server-authoritative.
	 * Uses DetourCrowd if available, else falls back to SimpleMoveToLocation,
	 * else feeds the goal to UWCrowdSubsystem for Boids-driven motion.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd")
	void SetCrowdGoal(FVector Dest);

	/** Clear any active crowd goal — unit will halt or fall back to idle behavior. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd")
	void ClearCrowdGoal();

	/** Current goal. ZeroVector if none active. */
	UFUNCTION(BlueprintPure, Category = "UW|Crowd")
	FVector GetCrowdGoal() const { return CurrentGoal; }

	/** True while we still have a non-empty goal that has not been reached. */
	UFUNCTION(BlueprintPure, Category = "UW|Crowd")
	bool HasActiveGoal() const { return bHasGoal; }

	// ===== Formation slot =====

	/** Assign this unit to a slot index inside a formation. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Formation")
	void SetFormationSlot(int32 SlotIndex, UUWFormationComponent* Owner);

	/** Detach from any formation. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Formation")
	void ClearFormationSlot();

	UFUNCTION(BlueprintPure, Category = "UW|Crowd|Formation")
	int32 GetFormationSlot() const { return FormationSlotIndex; }

	UFUNCTION(BlueprintPure, Category = "UW|Crowd|Formation")
	UUWFormationComponent* GetFormationOwner() const { return FormationOwner.Get(); }

	// ===== Selection =====

	/** Server-side: mark unit selected. Replicated. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Selection")
	void SetSelected(bool bNewSelected);

	UFUNCTION(BlueprintPure, Category = "UW|Crowd|Selection")
	bool IsSelected() const { return bSelected; }

	// ===== Stance =====

	/** Apply a behavior stance tag (Aggressive / Defensive / HoldGround). */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Stance")
	void SetStanceTag(FGameplayTag InStanceTag);

	UFUNCTION(BlueprintPure, Category = "UW|Crowd|Stance")
	FGameplayTag GetStanceTag() const { return StanceTag; }

	// ===== Delegates =====

	UPROPERTY(BlueprintAssignable, Category = "UW|Crowd|Events")
	FUWCrowdSelectedDelegate OnSelected;

	UPROPERTY(BlueprintAssignable, Category = "UW|Crowd|Events")
	FUWCrowdDeselectedDelegate OnDeselected;

	UPROPERTY(BlueprintAssignable, Category = "UW|Crowd|Events")
	FUWCrowdGoalReachedDelegate OnGoalReached;

	// ===== Tunables =====

	/** Master switch: if false this component is ignored by the subsystem entirely. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd")
	bool bIsCrowdManaged = true;

	/** Radius used for neighbor avoidance + Boids separation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd",
	          meta = (ClampMin = "1.0", ClampMax = "1000.0"))
	float AvoidanceRadius = 80.f;

	/** Cap on character movement speed when crowd-driven. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd",
	          meta = (ClampMin = "10.0", ClampMax = "5000.0"))
	float MaxSpeed = 600.f;

	/** Distance from CurrentGoal at which we count as "arrived" and emit OnGoalReached. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd",
	          meta = (ClampMin = "1.0"))
	float ArrivalRadius = 100.f;

	/** Boids separation weight applied by the subsystem when no goal is set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd|Boids",
	          meta = (ClampMin = "0.0"))
	float SeparationWeight = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd|Boids",
	          meta = (ClampMin = "0.0"))
	float AlignmentWeight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Crowd|Boids",
	          meta = (ClampMin = "0.0"))
	float CohesionWeight = 0.7f;

protected:
	/** Replicated selection state — client HUD mirrors it via OnRep_Selected. */
	UPROPERTY(ReplicatedUsing = OnRep_Selected, BlueprintReadOnly, Category = "UW|Crowd|Selection")
	bool bSelected = false;

	/** Replicated current goal so cosmetic effects (move marker decals) can mirror it. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Crowd")
	FVector CurrentGoal = FVector::ZeroVector;

	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Crowd")
	bool bHasGoal = false;

	/** Active stance tag — Aggressive / Defensive / HoldGround. Replicated. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Crowd|Stance")
	FGameplayTag StanceTag;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Crowd|Formation")
	int32 FormationSlotIndex = INDEX_NONE;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Crowd|Formation")
	TWeakObjectPtr<UUWFormationComponent> FormationOwner;

	UFUNCTION()
	void OnRep_Selected();

	/** Apply MaxSpeed to UCharacterMovementComponent / IUWNPCLocomotion if present. */
	void ApplyMaxSpeedToOwner();

	/** Drive owner toward CurrentGoal via the best available locomotion layer. */
	bool TryDispatchMovement(const FVector& Dest);

	/** Resolve the world UWCrowdSubsystem, may be nullptr in editor / preview worlds. */
	UUWCrowdSubsystem* GetCrowdSubsystem() const;
};
