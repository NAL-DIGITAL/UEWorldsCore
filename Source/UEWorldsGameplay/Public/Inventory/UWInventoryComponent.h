// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Inventory/UWInventoryTypes.h"
#include "UWInventoryComponent.generated.h"

class UUWItem;

/**
 * UWInventoryComponent - Manages actor inventory.
 * Supports slots, stacking, equipment, and item usage.
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent))
class UEWORLDSGAMEPLAY_API UUWInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWInventoryComponent();

	// ========== Configuration ==========

	/** Number of inventory slots */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Config", meta = (ClampMin = "1"))
	int32 InventorySize = 20;

	/** Maximum weight capacity (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Config", meta = (ClampMin = "0.0"))
	float MaxWeight = 0.0f;

	/** If true, auto-stacks items when adding */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Config")
	bool bAutoStack = true;

	// ========== State ==========

	/** Get all inventory slots */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|State")
	const TArray<FUWInventorySlot>& GetSlots() const { return Slots; }

	/** Get slot at index */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|State")
	FUWInventorySlot GetSlot(int32 SlotIndex) const;

	/** Get current total weight */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|State")
	float GetCurrentWeight() const;

	/** Get number of free slots */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|State")
	int32 GetFreeSlotCount() const;

	/** Get total count of specific item */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|State")
	int32 GetItemCount(UUWItem* Item) const;

	/** Check if has item */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|State")
	bool HasItem(UUWItem* Item, int32 MinCount = 1) const;

	/** Find slot containing item */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|State")
	int32 FindItemSlot(UUWItem* Item) const;

	/** Find first empty slot */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|State")
	int32 FindEmptySlot() const;

	// ========== Operations ==========

	/** Add item to inventory */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Operations")
	bool AddItem(UUWItem* Item, int32 Count = 1, int32 PreferredSlot = -1);

	/** Add item stack to inventory */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Operations")
	bool AddItemStack(const FUWItemStack& ItemStack, int32 PreferredSlot = -1);

	/** Remove item from inventory */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Operations")
	bool RemoveItem(UUWItem* Item, int32 Count = 1);

	/** Remove item from specific slot */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Operations")
	bool RemoveItemFromSlot(int32 SlotIndex, int32 Count = 1);

	/** Move item between slots */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Operations")
	bool MoveItem(int32 FromSlot, int32 ToSlot, int32 Count = -1);

	/** Swap items between slots */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Operations")
	bool SwapSlots(int32 SlotA, int32 SlotB);

	/** Split stack */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Operations")
	bool SplitStack(int32 SlotIndex, int32 SplitCount, int32 TargetSlot = -1);

	/** Clear slot */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Operations")
	void ClearSlot(int32 SlotIndex);

	/** Clear all inventory */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Operations")
	void ClearAll();

	// ========== Item Usage ==========

	/** Use item in slot */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Usage")
	bool UseItem(int32 SlotIndex);

	/** Use specific item */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Usage")
	bool UseItemByType(UUWItem* Item);

	// ========== Equipment ==========

	/** Get equipped item by slot tag (UW.Slot.MainHand, etc.) */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|Equipment")
	FUWItemStack GetEquippedItem(FGameplayTag SlotTag) const;

	/** Equip item from inventory slot */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Equipment")
	bool EquipItem(int32 InventorySlot);

	/** Unequip item from equipment slot tag */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Equipment")
	bool UnequipItem(FGameplayTag SlotTag);

	/** Check if equipment slot tag is filled */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|Equipment")
	bool IsSlotEquipped(FGameplayTag SlotTag) const;

	/** Get all equipped entries */
	UFUNCTION(BlueprintPure, Category = "UW Inventory|Equipment")
	const TArray<FUWEquipmentEntry>& GetEquippedItems() const { return EquippedItems; }

	// ========== Events ==========

	/** Called when inventory changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Inventory|Events")
	FUWInventoryChangedDelegate OnInventoryChanged;

	/** Called when item is used */
	UPROPERTY(BlueprintAssignable, Category = "UW Inventory|Events")
	FUWItemUsedDelegate OnItemUsed;

	/** Called when item is equipped/unequipped */
	UPROPERTY(BlueprintAssignable, Category = "UW Inventory|Events")
	FUWItemEquippedDelegate OnItemEquipped;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event for item added */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Inventory|Events", meta = (DisplayName = "On Item Added"))
	void K2_OnItemAdded(UUWItem* Item, int32 Count, int32 SlotIndex);

	/** Blueprint event for item removed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Inventory|Events", meta = (DisplayName = "On Item Removed"))
	void K2_OnItemRemoved(UUWItem* Item, int32 Count, int32 SlotIndex);

	/** Blueprint event for item used */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Inventory|Events", meta = (DisplayName = "On Item Used"))
	void K2_OnItemUsed(UUWItem* Item);

	/** Apply item use effects */
	virtual void ApplyItemEffects(UUWItem* Item, AActor* User);

	/** Apply equipment effects */
	virtual void ApplyEquipmentEffects(UUWItem* Item, bool bEquipping);

private:
	/** Inventory slots */
	UPROPERTY(ReplicatedUsing = OnRep_Slots)
	TArray<FUWInventorySlot> Slots;

	/** Equipment slots (TArray for replication support) */
	UPROPERTY(ReplicatedUsing = OnRep_Equipment)
	TArray<FUWEquipmentEntry> EquippedItems;

	/** Item cooldowns */
	TMap<UUWItem*, float> ItemCooldowns;

	UFUNCTION()
	void OnRep_Slots();

	UFUNCTION()
	void OnRep_Equipment();

	/** Initialize slots */
	void InitializeSlots();

	/** Find best slot for stacking */
	int32 FindStackableSlot(UUWItem* Item) const;

	/** Notify slot changed */
	void NotifySlotChanged(int32 SlotIndex);

	/** Check if weight allows adding item */
	bool CanAddWeight(float AdditionalWeight) const;
};
