// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/SaveGame.h"
#include "Inventory/UWInventoryTypes.h"
#include "UWStashComponent.generated.h"

class UUWInventoryComponent;

/**
 * Save game object for persistent stash data.
 * Stored in its own save slot separate from match data.
 */
UCLASS()
class UWINVENTORY_API UUWStashSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	/** All items in the stash */
	UPROPERTY(SaveGame)
	TArray<FUWItemStack> Items;
};

/** Delegate for stash changes */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWStashChangedDelegate, UUWStashComponent*, Stash, int32, SlotIndex);

/**
 * UWStashComponent - Persistent cross-match inventory.
 * Items stored here are never at risk during a raid/match. Players transfer
 * items between their active UWInventoryComponent and the stash before and
 * after each match (extraction shooter pattern).
 *
 * Persists via UGameplayStatics::SaveGameToSlot independently of the main
 * save system, so stash data survives match failures and deaths.
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent))
class UWINVENTORY_API UUWStashComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWStashComponent();

	// ========== Configuration ==========

	/** Maximum number of stash slots */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Stash|Config", meta = (ClampMin = "1"))
	int32 MaxStashSlots = 50;

	/** Save slot name for stash persistence */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Stash|Config")
	FString StashSaveSlot = TEXT("PlayerStash");

	/** If true, automatically loads stash on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Stash|Config")
	bool bAutoLoad = true;

	// ========== State ==========

	/** Get all stash items */
	UFUNCTION(BlueprintPure, Category = "UW Stash|State")
	const TArray<FUWItemStack>& GetStashItems() const { return StashItems; }

	/** Get item at specific slot */
	UFUNCTION(BlueprintPure, Category = "UW Stash|State")
	FUWItemStack GetStashItem(int32 SlotIndex) const;

	/** Check if stash is full */
	UFUNCTION(BlueprintPure, Category = "UW Stash|State")
	bool IsStashFull() const;

	/** Get number of free slots */
	UFUNCTION(BlueprintPure, Category = "UW Stash|State")
	int32 GetFreeSlots() const;

	/** Get total number of occupied slots */
	UFUNCTION(BlueprintPure, Category = "UW Stash|State")
	int32 GetOccupiedSlots() const;

	// ========== Operations ==========

	/** Add an item stack to stash. Returns true if there was room. */
	UFUNCTION(BlueprintCallable, Category = "UW Stash|Operations")
	bool AddToStash(const FUWItemStack& Item);

	/** Remove items from a specific stash slot. Returns true on success. */
	UFUNCTION(BlueprintCallable, Category = "UW Stash|Operations")
	bool RemoveFromStash(int32 SlotIndex, int32 Count = 1);

	/** Transfer an item from stash to active inventory (pre-raid loadout). */
	UFUNCTION(BlueprintCallable, Category = "UW Stash|Operations")
	bool TransferToInventory(int32 StashSlot, UUWInventoryComponent* Target);

	/** Transfer an item from active inventory to stash (post-extraction). */
	UFUNCTION(BlueprintCallable, Category = "UW Stash|Operations")
	bool TransferFromInventory(UUWInventoryComponent* Source, int32 InvSlot);

	/** Transfer ALL items from an inventory to stash (bulk post-extraction). */
	UFUNCTION(BlueprintCallable, Category = "UW Stash|Operations")
	int32 TransferAllFromInventory(UUWInventoryComponent* Source);

	// ========== Persistence ==========

	/** Save stash to disk */
	UFUNCTION(BlueprintCallable, Category = "UW Stash|Persistence")
	bool SaveStash();

	/** Load stash from disk */
	UFUNCTION(BlueprintCallable, Category = "UW Stash|Persistence")
	bool LoadStash();

	// ========== Events ==========

	/** Called when stash contents change */
	UPROPERTY(BlueprintAssignable, Category = "UW Stash|Events")
	FUWStashChangedDelegate OnStashChanged;

protected:
	virtual void BeginPlay() override;

private:
	/** Stash item storage. Index is slot index. Invalid entries are empty slots. */
	UPROPERTY()
	TArray<FUWItemStack> StashItems;

	/** Find first empty slot in stash. Returns -1 if full. */
	int32 FindEmptyStashSlot() const;

	/** Initialize stash slots to MaxStashSlots size */
	void InitializeSlots();
};
