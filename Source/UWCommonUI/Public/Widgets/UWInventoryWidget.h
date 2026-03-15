// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "Inventory/UWInventoryTypes.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "UWInventoryWidget.generated.h"

/**
 * Base widget for displaying inventory.
 * Provides common functionality for inventory UI.
 */
UCLASS(Abstract)
class UWCOMMONUI_API UUWInventoryWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UUWInventoryWidget(const FObjectInitializer& ObjectInitializer);

	// Bind to an inventory component
	UFUNCTION(BlueprintCallable, Category = "UW|Inventory")
	void BindToInventory(UUWInventoryComponent* InInventory);

	// Unbind from current inventory
	UFUNCTION(BlueprintCallable, Category = "UW|Inventory")
	void UnbindFromInventory();

	// Get bound inventory
	UFUNCTION(BlueprintPure, Category = "UW|Inventory")
	UUWInventoryComponent* GetBoundInventory() const { return BoundInventory.Get(); }

protected:
	// UCommonActivatableWidget interface
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;

	// Called when inventory changes (slot changed)
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Inventory")
	void OnInventorySlotChanged(int32 SlotIndex, const FUWItemStack& ItemStack);

	// Called to refresh entire inventory display
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Inventory")
	void OnRefreshInventory();

	// Called when item is equipped/unequipped
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Inventory")
	void OnItemEquipped(UUWItem* Item, FGameplayTag SlotTag, bool bEquipped);

	// Handle inventory change notification
	UFUNCTION()
	void HandleInventoryChanged(UUWInventoryComponent* Inventory, int32 SlotIndex, const FUWItemStack& ItemStack);

	// Handle item equipped notification
	UFUNCTION()
	void HandleItemEquipped(UUWInventoryComponent* Inventory, UUWItem* Item, FGameplayTag SlotTag, bool bEquipped);

private:
	UPROPERTY()
	TWeakObjectPtr<UUWInventoryComponent> BoundInventory;
};
