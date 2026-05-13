// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWCrowdSubsystem.generated.h"

class UUWCrowdComponent;
class UUWFormationComponent;
class AActor;

/**
 * RTS command verbs dispatched by UUWCrowdSubsystem.
 *
 * Move: walk to a world location.
 * Attack: pursue a specific target actor, engage when in range.
 * Hold: clear any active goal, set HoldGround stance.
 */
UENUM(BlueprintType)
enum class EUWCrowdCommand : uint8
{
	Move    UMETA(DisplayName = "Move"),
	Attack  UMETA(DisplayName = "Attack"),
	Hold    UMETA(DisplayName = "Hold Ground"),
};

/**
 * UWCrowdSubsystem — Per-world coordinator for crowd units, formations, and
 * RTS-style commands.
 *
 * Responsibilities:
 *   - Track every active UUWCrowdComponent so spatial queries (box / radius)
 *     can resolve selection candidates without doing component iteration.
 *   - Track every UUWFormationComponent so the editor / Lua / AI Editor can
 *     enumerate active groups.
 *   - Apply Boids-style separation / alignment / cohesion forces for units
 *     that have no active SetCrowdGoal — fills the gap between scripted
 *     orders and idle wandering.
 *   - Provide CommandMove / CommandAttack / CommandHold helpers that act on
 *     either an explicit actor list or every selected unit.
 *
 * WorldSubsystem (not GameInstance) — crowd state is per-level.
 */
UCLASS()
class UWAI_API UUWCrowdSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// ===== UWorldSubsystem =====
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// ===== UTickableWorldSubsystem =====
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ===== Registration =====

	/** Called by UUWCrowdComponent::BeginPlay. Safe to call with nullptr (no-op). */
	void RegisterCrowdComponent(UUWCrowdComponent* Component);

	/** Called by UUWCrowdComponent::EndPlay. */
	void UnregisterCrowdComponent(UUWCrowdComponent* Component);

	/** Called by UUWFormationComponent::BeginPlay. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Formation")
	void RegisterFormation(UUWFormationComponent* Formation);

	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Formation")
	void UnregisterFormation(UUWFormationComponent* Formation);

	// ===== Queries =====

	/**
	 * Return every crowd-managed actor whose owner location lies inside the
	 * world-space AABB. Used by UUWCrowdSelectionComponent for box select.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Query")
	TArray<AActor*> GetCrowdActorsInBox(const FBox& Selection) const;

	/** Variant accepting a sphere — convenient for ability radius selection. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Query")
	TArray<AActor*> GetCrowdActorsInRadius(FVector Center, float Radius) const;

	/** Return all currently-selected (bSelected) crowd actors. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Query")
	TArray<AActor*> GetSelectedActors() const;

	/** Return all registered formations (dead refs filtered out). */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Formation")
	TArray<UUWFormationComponent*> GetActiveFormations() const;

	// ===== Boids =====

	/**
	 * Apply Boids forces (separation / alignment / cohesion) to every supplied
	 * crowd component that does NOT have an active SetCrowdGoal. Uses naive
	 * O(N^2) neighbor search — caller is expected to pre-cluster units so each
	 * call has bounded N (typical 32). The component's owner velocity is
	 * mutated via the underlying character movement component.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Boids")
	void ApplyBoidsForces(const TArray<UUWCrowdComponent*>& Components, float DeltaTime);

	// ===== RTS commands =====

	/** Issue a Move command to the supplied actors. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Command")
	void CommandMove(const TArray<AActor*>& Units, FVector Destination);

	/** Issue an Attack command — pursue Target until killed / out of bounds. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Command")
	void CommandAttack(const TArray<AActor*>& Units, AActor* Target);

	/** Issue a Hold command — clear goals + apply HoldGround stance. */
	UFUNCTION(BlueprintCallable, Category = "UW|Crowd|Command")
	void CommandHold(const TArray<AActor*>& Units);

	/** Pull the registered components into a transient array — internal use only. */
	TArray<UUWCrowdComponent*> CompactRegisteredComponents() const;

protected:
	/** Live registry of crowd components. WeakObjectPtr so destroyed actors auto-clear. */
	UPROPERTY()
	TArray<TWeakObjectPtr<UUWCrowdComponent>> RegisteredComponents;

	/** Live registry of formations. */
	UPROPERTY()
	TArray<TWeakObjectPtr<UUWFormationComponent>> RegisteredFormations;

	/** Apply a single Boids vector update to a component. */
	void ApplyBoidsToComponent(UUWCrowdComponent* Component,
	                           const FVector& Separation,
	                           const FVector& Alignment,
	                           const FVector& Cohesion,
	                           float DeltaTime) const;
};
