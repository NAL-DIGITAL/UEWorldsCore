// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWInventoryWidget.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "UWCommonUI.h"

UUWInventoryWidget::UUWInventoryWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

void UUWInventoryWidget::BindToInventory(UUWInventoryComponent* InInventory)
{
	UnbindFromInventory();

	if (!InInventory)
	{
		return;
	}

	BoundInventory = InInventory;

	// Bind to inventory events
	InInventory->OnInventoryChanged.AddDynamic(this, &UUWInventoryWidget::HandleInventoryChanged);
	InInventory->OnItemEquipped.AddDynamic(this, &UUWInventoryWidget::HandleItemEquipped);

	// Initial refresh
	OnRefreshInventory();
}

void UUWInventoryWidget::UnbindFromInventory()
{
	if (UUWInventoryComponent* Inventory = BoundInventory.Get())
	{
		Inventory->OnInventoryChanged.RemoveAll(this);
		Inventory->OnItemEquipped.RemoveAll(this);
	}

	BoundInventory.Reset();
}

void UUWInventoryWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	// Auto-bind to local player's inventory if not already bound
	if (!BoundInventory.IsValid())
	{
		if (APlayerController* PC = GetOwningPlayer())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				if (UUWInventoryComponent* Inventory = Pawn->FindComponentByClass<UUWInventoryComponent>())
				{
					BindToInventory(Inventory);
				}
			}
		}
	}
}

void UUWInventoryWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
}

void UUWInventoryWidget::OnInventorySlotChanged_Implementation(int32 SlotIndex, const FUWItemStack& ItemStack)
{
	// Blueprint should override to update specific slot
}

void UUWInventoryWidget::OnRefreshInventory_Implementation()
{
	// Blueprint should override to update entire inventory display
}

void UUWInventoryWidget::OnItemEquipped_Implementation(UUWItem* Item, EUWEquipmentSlot EquipSlot, bool bEquipped)
{
	// Blueprint should override to update equipment display
}

void UUWInventoryWidget::HandleInventoryChanged(UUWInventoryComponent* Inventory, int32 SlotIndex, const FUWItemStack& ItemStack)
{
	OnInventorySlotChanged(SlotIndex, ItemStack);
}

void UUWInventoryWidget::HandleItemEquipped(UUWInventoryComponent* Inventory, UUWItem* Item, EUWEquipmentSlot EquipSlot, bool bEquipped)
{
	OnItemEquipped(Item, EquipSlot, bEquipped);
}
