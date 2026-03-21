// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UWQuickBarComponent.generated.h"

class UUWItem;

/**
 * Slot in the quick bar — holds a reference to an inventory item.
 */
USTRUCT(BlueprintType)
struct UWINVENTORY_API FUWQuickBarSlot
{
	GENERATED_BODY()

	/** Item in this slot (nullptr = empty) */
	UPROPERTY(BlueprintReadOnly, Category = "QuickBar")
	TObjectPtr<UUWItem> Item = nullptr;

	/** Whether this slot is locked (cannot be changed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "QuickBar")
	bool bLocked = false;

	bool IsEmpty() const { return Item == nullptr; }
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnQuickBarSlotChanged, int32, SlotIndex, UUWItem*, NewItem);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuickBarActiveChanged, int32, NewActiveSlot);

/**
 * Quick bar component for fast item/weapon switching.
 * Inspired by EternalCrusadeResurrection's multi-channel QuickBar.
 *
 * Provides numbered slots (1-9) for quick access to inventory items.
 * Supports cycling through slots and direct selection.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWINVENTORY_API UUWQuickBarComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWQuickBarComponent();

	// --- Configuration ---

	/** Number of quick bar slots */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|QuickBar", meta = (ClampMin = "1", ClampMax = "10"))
	int32 SlotCount = 5;

	// --- Slot Management ---

	/** Set item in a specific slot. Returns true if successful. */
	UFUNCTION(BlueprintCallable, Category = "UW|QuickBar")
	bool SetSlot(int32 SlotIndex, UUWItem* Item);

	/** Clear a slot. */
	UFUNCTION(BlueprintCallable, Category = "UW|QuickBar")
	void ClearSlot(int32 SlotIndex);

	/** Get item in a slot. */
	UFUNCTION(BlueprintPure, Category = "UW|QuickBar")
	UUWItem* GetSlotItem(int32 SlotIndex) const;

	/** Is a slot empty? */
	UFUNCTION(BlueprintPure, Category = "UW|QuickBar")
	bool IsSlotEmpty(int32 SlotIndex) const;

	/** Get all slots. */
	UFUNCTION(BlueprintCallable, Category = "UW|QuickBar")
	TArray<FUWQuickBarSlot> GetAllSlots() const { return Slots; }

	// --- Active Slot ---

	/** Set the active slot index. */
	UFUNCTION(BlueprintCallable, Category = "UW|QuickBar")
	void SetActiveSlot(int32 SlotIndex);

	/** Get the currently active slot index. */
	UFUNCTION(BlueprintPure, Category = "UW|QuickBar")
	int32 GetActiveSlotIndex() const { return ActiveSlotIndex; }

	/** Get the item in the active slot. */
	UFUNCTION(BlueprintPure, Category = "UW|QuickBar")
	UUWItem* GetActiveItem() const;

	/** Cycle to the next non-empty slot. */
	UFUNCTION(BlueprintCallable, Category = "UW|QuickBar")
	void CycleNext();

	/** Cycle to the previous non-empty slot. */
	UFUNCTION(BlueprintCallable, Category = "UW|QuickBar")
	void CyclePrevious();

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "UW|QuickBar")
	FOnQuickBarSlotChanged OnSlotChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|QuickBar")
	FOnQuickBarActiveChanged OnActiveSlotChanged;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TArray<FUWQuickBarSlot> Slots;

	UPROPERTY()
	int32 ActiveSlotIndex = 0;

	bool IsValidSlot(int32 Index) const { return Index >= 0 && Index < Slots.Num(); }
};
