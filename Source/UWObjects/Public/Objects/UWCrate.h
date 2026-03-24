// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Objects/UWDestructibleObject.h"
#include "UWCrate.generated.h"

class UUWLootTable;
struct FUWItemStack;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCrateDelegate, AUWCrate*, Crate);

/**
 * UWCrate - Breakable storage container.
 * Inherits from UWDestructibleObject for the damage/break pipeline.
 * Drops loot from a LootTable when destroyed. Can optionally respawn.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWCrate : public AUWDestructibleObject
{
	GENERATED_BODY()

public:
	AUWCrate();

	// ========== Settings ==========

	/** Loot table to generate items from when broken */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Crate|Settings")
	TObjectPtr<UUWLootTable> LootTable;

	/** If true, the crate respawns after destruction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Crate|Settings")
	bool bRespawns = false;

	/** Delay before the crate respawns (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Crate|Settings", meta = (EditCondition = "bRespawns", ClampMin = "0.0"))
	float RespawnDelay = 10.0f;

	/** Minimum force required to break (impulse threshold for physics impacts) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Crate|Settings", meta = (ClampMin = "0.0"))
	float BreakForce = 500.0f;

	// ========== State ==========

	/** Has the crate been broken? */
	UPROPERTY(BlueprintReadOnly, Category = "UW Crate|State", ReplicatedUsing = OnRep_IsBroken)
	bool bIsCrateBroken = false;

	// ========== Events ==========

	/** Called when the crate breaks */
	UPROPERTY(BlueprintAssignable, Category = "UW Crate|Events")
	FUWCrateDelegate OnCrateBroken;

	/** Called when the crate respawns */
	UPROPERTY(BlueprintAssignable, Category = "UW Crate|Events")
	FUWCrateDelegate OnCrateRespawned;

	// ========== Control ==========

	/** Generate and return loot from the loot table */
	UFUNCTION(BlueprintCallable, Category = "UW Crate|Control")
	TArray<FUWItemStack> GenerateLoot();

	/** Force respawn the crate immediately */
	UFUNCTION(BlueprintCallable, Category = "UW Crate|Control")
	void Respawn();

	// ========== Primitive Overrides ==========
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Override damage to add loot and respawn on break */
	virtual float ApplyDamage_Implementation(const FUWDamageContext& Context) override;

	/** Blueprint event when crate breaks */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Crate|Events", meta = (DisplayName = "On Crate Broken"))
	void K2_OnCrateBroken();

	/** Blueprint event when crate respawns */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Crate|Events", meta = (DisplayName = "On Crate Respawned"))
	void K2_OnCrateRespawned();

	UFUNCTION()
	void OnRep_IsBroken();

private:
	/** Timer handle for respawn */
	FTimerHandle RespawnTimerHandle;

	/** Handle respawn timer */
	void HandleRespawn();
};
