// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Containers/Ticker.h"
#include "UWAttackManagerTypes.h"
#include "UWAttackManagerSubsystem.generated.h"

/**
 * UUWAttackManagerSubsystem — "Kung-Fu Circle" combat slot manager.
 *
 * Prevents all NPCs from attacking a target simultaneously by managing
 * attack grids around each target. NPCs must:
 *   1. RequestSlot() — reserve a position around the target (grid capacity)
 *   2. RequestAttack() — reserve permission to swing (attack capacity)
 *   3. ReleaseAttack() — when attack animation finishes
 *   4. ReleaseSlot() — when disengaging
 *
 * Based on Game AI Pro's "Belgian AI" pattern from Kingdoms of Amalur.
 * Capacity values can be tuned per-target via SetDifficultyCapacities().
 */
UCLASS()
class UWAI_API UUWAttackManagerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Get or create an attack grid for a target actor */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Combat")
	FUWAttackGrid& GetOrCreateGrid(AActor* TargetActor);

	/**
	 * Request a slot in the target's attack grid.
	 * @param NPC         The NPC requesting the slot
	 * @param Target      The target being attacked
	 * @param GridWeight  How much grid capacity this NPC consumes (default 4)
	 * @return            Granted if slot assigned, or a denial reason
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Combat")
	EUWSlotResult RequestSlot(AActor* NPC, AActor* Target, int32 GridWeight = 4);

	/**
	 * Request permission to attack (NPC must already have a slot).
	 * @param NPC           The NPC requesting to attack
	 * @param Target        The target being attacked
	 * @param AttackWeight  How much attack capacity this attack consumes (default 3)
	 * @return              True if attack granted, false if denied
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Combat")
	bool RequestAttack(AActor* NPC, AActor* Target, int32 AttackWeight = 3);

	/** Release the NPC's slot (also releases any active attack) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Combat")
	void ReleaseSlot(AActor* NPC, AActor* Target);

	/** Release only the attack capacity (call when attack animation ends) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Combat")
	void ReleaseAttack(AActor* NPC, AActor* Target);

	/** Get the world position an NPC should move toward for its assigned slot */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Combat")
	FVector GetSlotPosition(AActor* NPC, AActor* Target) const;

	/** Check whether the NPC currently holds a slot against the target */
	UFUNCTION(BlueprintPure, Category = "UW|AI|Combat")
	bool HasSlot(AActor* NPC, AActor* Target) const;

	/** Adjust grid and attack capacities for difficulty scaling */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Combat")
	void SetDifficultyCapacities(AActor* Target, int32 NewGridCapacity, int32 NewAttackCapacity);

	/** Remove a grid entirely (e.g., when the target dies) */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Combat")
	void RemoveGrid(AActor* Target);

protected:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Tick callback: recalculate positions, cleanup dead NPCs, prune dead grids */
	bool TickManager(float DeltaTime);

	/** All active attack grids, keyed by target actor */
	TMap<TWeakObjectPtr<AActor>, FUWAttackGrid> Grids;

	/** Ticker handle for frame-tick via FTSTicker */
	FTSTicker::FDelegateHandle TickHandle;
};
