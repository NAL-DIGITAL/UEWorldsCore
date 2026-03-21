// Copyright NALWorlds Team. All Rights Reserved.

#include "Inventory/UWQuickBarComponent.h"
#include "Inventory/UWItem.h"

UUWQuickBarComponent::UUWQuickBarComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWQuickBarComponent::BeginPlay()
{
	Super::BeginPlay();

	// Initialize slots
	Slots.SetNum(SlotCount);
}

bool UUWQuickBarComponent::SetSlot(int32 SlotIndex, UUWItem* Item)
{
	if (!IsValidSlot(SlotIndex))
	{
		return false;
	}

	if (Slots[SlotIndex].bLocked)
	{
		return false;
	}

	Slots[SlotIndex].Item = Item;
	OnSlotChanged.Broadcast(SlotIndex, Item);

	return true;
}

void UUWQuickBarComponent::ClearSlot(int32 SlotIndex)
{
	if (!IsValidSlot(SlotIndex) || Slots[SlotIndex].bLocked)
	{
		return;
	}

	Slots[SlotIndex].Item = nullptr;
	OnSlotChanged.Broadcast(SlotIndex, nullptr);
}

UUWItem* UUWQuickBarComponent::GetSlotItem(int32 SlotIndex) const
{
	if (!IsValidSlot(SlotIndex))
	{
		return nullptr;
	}
	return Slots[SlotIndex].Item;
}

bool UUWQuickBarComponent::IsSlotEmpty(int32 SlotIndex) const
{
	if (!IsValidSlot(SlotIndex))
	{
		return true;
	}
	return Slots[SlotIndex].IsEmpty();
}

void UUWQuickBarComponent::SetActiveSlot(int32 SlotIndex)
{
	if (!IsValidSlot(SlotIndex))
	{
		return;
	}

	if (ActiveSlotIndex != SlotIndex)
	{
		ActiveSlotIndex = SlotIndex;
		OnActiveSlotChanged.Broadcast(ActiveSlotIndex);
	}
}

UUWItem* UUWQuickBarComponent::GetActiveItem() const
{
	return GetSlotItem(ActiveSlotIndex);
}

void UUWQuickBarComponent::CycleNext()
{
	if (Slots.Num() == 0)
	{
		return;
	}

	int32 StartIndex = ActiveSlotIndex;
	int32 NextIndex = (ActiveSlotIndex + 1) % Slots.Num();

	while (NextIndex != StartIndex)
	{
		if (!Slots[NextIndex].IsEmpty())
		{
			SetActiveSlot(NextIndex);
			return;
		}
		NextIndex = (NextIndex + 1) % Slots.Num();
	}
}

void UUWQuickBarComponent::CyclePrevious()
{
	if (Slots.Num() == 0)
	{
		return;
	}

	int32 StartIndex = ActiveSlotIndex;
	int32 PrevIndex = (ActiveSlotIndex - 1 + Slots.Num()) % Slots.Num();

	while (PrevIndex != StartIndex)
	{
		if (!Slots[PrevIndex].IsEmpty())
		{
			SetActiveSlot(PrevIndex);
			return;
		}
		PrevIndex = (PrevIndex - 1 + Slots.Num()) % Slots.Num();
	}
}
