// Copyright NALWorlds Team. All Rights Reserved.

#include "Inventory/UWStashComponent.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "Kismet/GameplayStatics.h"
#include "UWInventory.h"

UUWStashComponent::UUWStashComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWStashComponent::BeginPlay()
{
	Super::BeginPlay();

	InitializeSlots();

	if (bAutoLoad)
	{
		LoadStash();
	}
}

void UUWStashComponent::InitializeSlots()
{
	if (StashItems.Num() < MaxStashSlots)
	{
		StashItems.SetNum(MaxStashSlots);
	}
}

// ========== State ==========

FUWItemStack UUWStashComponent::GetStashItem(int32 SlotIndex) const
{
	if (StashItems.IsValidIndex(SlotIndex))
	{
		return StashItems[SlotIndex];
	}
	return FUWItemStack();
}

bool UUWStashComponent::IsStashFull() const
{
	return GetFreeSlots() == 0;
}

int32 UUWStashComponent::GetFreeSlots() const
{
	int32 Count = 0;
	for (const FUWItemStack& Stack : StashItems)
	{
		if (!Stack.IsValid())
		{
			Count++;
		}
	}
	return Count;
}

int32 UUWStashComponent::GetOccupiedSlots() const
{
	int32 Count = 0;
	for (const FUWItemStack& Stack : StashItems)
	{
		if (Stack.IsValid())
		{
			Count++;
		}
	}
	return Count;
}

int32 UUWStashComponent::FindEmptyStashSlot() const
{
	for (int32 i = 0; i < StashItems.Num(); i++)
	{
		if (!StashItems[i].IsValid())
		{
			return i;
		}
	}
	return -1;
}

// ========== Operations ==========

bool UUWStashComponent::AddToStash(const FUWItemStack& Item)
{
	if (!Item.IsValid())
	{
		return false;
	}

	// Try stacking with existing items first
	if (Item.Item && Item.Item->bStackable && Item.Durability < 0.0f && Item.CustomData.Num() == 0)
	{
		for (int32 i = 0; i < StashItems.Num(); i++)
		{
			FUWItemStack& Existing = StashItems[i];
			if (Existing.IsValid() && Existing.CanStackWith(Item))
			{
				const int32 SpaceInStack = Item.Item->MaxStackSize - Existing.Count;
				if (SpaceInStack >= Item.Count)
				{
					Existing.Count += Item.Count;
					OnStashChanged.Broadcast(this, i);

					UE_LOG(LogUWInventory, Verbose, TEXT("Stash: Stacked %d x %s into slot %d"),
						Item.Count,
						Item.Item ? *Item.Item->DisplayName.ToString() : TEXT("(null)"),
						i);
					return true;
				}
			}
		}
	}

	// Find an empty slot
	const int32 EmptySlot = FindEmptyStashSlot();
	if (EmptySlot < 0)
	{
		UE_LOG(LogUWInventory, Warning, TEXT("Stash: No room for %s (stash full, %d/%d slots)"),
			Item.Item ? *Item.Item->DisplayName.ToString() : TEXT("(null)"),
			GetOccupiedSlots(), MaxStashSlots);
		return false;
	}

	StashItems[EmptySlot] = Item;
	OnStashChanged.Broadcast(this, EmptySlot);

	UE_LOG(LogUWInventory, Verbose, TEXT("Stash: Added %d x %s to slot %d"),
		Item.Count,
		Item.Item ? *Item.Item->DisplayName.ToString() : TEXT("(null)"),
		EmptySlot);

	return true;
}

bool UUWStashComponent::RemoveFromStash(int32 SlotIndex, int32 Count)
{
	if (!StashItems.IsValidIndex(SlotIndex))
	{
		return false;
	}

	FUWItemStack& Stack = StashItems[SlotIndex];
	if (!Stack.IsValid())
	{
		return false;
	}

	if (Count <= 0)
	{
		return false;
	}

	if (Count >= Stack.Count)
	{
		// Remove entire stack
		UE_LOG(LogUWInventory, Verbose, TEXT("Stash: Removed all %d x %s from slot %d"),
			Stack.Count, *Stack.Item->DisplayName.ToString(), SlotIndex);
		Stack = FUWItemStack();
	}
	else
	{
		UE_LOG(LogUWInventory, Verbose, TEXT("Stash: Removed %d x %s from slot %d (%d remaining)"),
			Count, *Stack.Item->DisplayName.ToString(), SlotIndex, Stack.Count - Count);
		Stack.Count -= Count;
	}

	OnStashChanged.Broadcast(this, SlotIndex);
	return true;
}

bool UUWStashComponent::TransferToInventory(int32 StashSlot, UUWInventoryComponent* Target)
{
	if (!Target)
	{
		UE_LOG(LogUWInventory, Warning, TEXT("Stash: TransferToInventory called with null Target"));
		return false;
	}

	if (!StashItems.IsValidIndex(StashSlot))
	{
		return false;
	}

	FUWItemStack& StashStack = StashItems[StashSlot];
	if (!StashStack.IsValid())
	{
		return false;
	}

	// Check if the inventory has room
	if (Target->GetFreeSlotCount() <= 0)
	{
		// Still try — the inventory might be able to stack
		if (Target->FindItemSlot(StashStack.Item) < 0)
		{
			UE_LOG(LogUWInventory, Warning, TEXT("Stash: Cannot transfer %s to inventory — no free slots"),
				*StashStack.Item->DisplayName.ToString());
			return false;
		}
	}

	// Attempt to add to inventory
	FUWItemStack TransferStack = StashStack;
	if (!Target->AddItemStack(TransferStack))
	{
		UE_LOG(LogUWInventory, Warning, TEXT("Stash: Failed to add %s to inventory"),
			*StashStack.Item->DisplayName.ToString());
		return false;
	}

	// Clear the stash slot
	UE_LOG(LogUWInventory, Verbose, TEXT("Stash: Transferred %d x %s from stash slot %d to inventory"),
		StashStack.Count, *StashStack.Item->DisplayName.ToString(), StashSlot);

	StashStack = FUWItemStack();
	OnStashChanged.Broadcast(this, StashSlot);

	return true;
}

bool UUWStashComponent::TransferFromInventory(UUWInventoryComponent* Source, int32 InvSlot)
{
	if (!Source)
	{
		UE_LOG(LogUWInventory, Warning, TEXT("Stash: TransferFromInventory called with null Source"));
		return false;
	}

	FUWInventorySlot SourceSlot = Source->GetSlot(InvSlot);
	if (SourceSlot.IsEmpty())
	{
		return false;
	}

	// Try to add to stash
	if (!AddToStash(SourceSlot.ItemStack))
	{
		return false;
	}

	// Remove from inventory (entire slot)
	Source->RemoveItemFromSlot(InvSlot, SourceSlot.ItemStack.Count);

	UE_LOG(LogUWInventory, Verbose, TEXT("Stash: Transferred %d x %s from inventory slot %d to stash"),
		SourceSlot.ItemStack.Count, *SourceSlot.ItemStack.Item->DisplayName.ToString(), InvSlot);

	return true;
}

int32 UUWStashComponent::TransferAllFromInventory(UUWInventoryComponent* Source)
{
	if (!Source)
	{
		return 0;
	}

	int32 TransferredCount = 0;
	const TArray<FUWInventorySlot>& Slots = Source->GetSlots();

	// Iterate backwards so removing from slots doesn't invalidate indices
	for (int32 i = Slots.Num() - 1; i >= 0; i--)
	{
		if (!Slots[i].IsEmpty())
		{
			if (TransferFromInventory(Source, i))
			{
				TransferredCount++;
			}
		}
	}

	UE_LOG(LogUWInventory, Log, TEXT("Stash: Bulk transferred %d item stacks from inventory"),
		TransferredCount);

	return TransferredCount;
}

// ========== Persistence ==========

bool UUWStashComponent::SaveStash()
{
	UUWStashSaveGame* SaveObj = NewObject<UUWStashSaveGame>();
	if (!SaveObj)
	{
		UE_LOG(LogUWInventory, Error, TEXT("Stash: Failed to create save game object"));
		return false;
	}

	// Copy only valid items
	SaveObj->Items = StashItems;

	const bool bSuccess = UGameplayStatics::SaveGameToSlot(SaveObj, StashSaveSlot, 0);
	if (bSuccess)
	{
		UE_LOG(LogUWInventory, Log, TEXT("Stash: Saved %d items to slot '%s'"),
			GetOccupiedSlots(), *StashSaveSlot);
	}
	else
	{
		UE_LOG(LogUWInventory, Error, TEXT("Stash: Failed to save to slot '%s'"), *StashSaveSlot);
	}

	return bSuccess;
}

bool UUWStashComponent::LoadStash()
{
	if (!UGameplayStatics::DoesSaveGameExist(StashSaveSlot, 0))
	{
		UE_LOG(LogUWInventory, Verbose, TEXT("Stash: No save file found at slot '%s', starting fresh"),
			*StashSaveSlot);
		InitializeSlots();
		return false;
	}

	USaveGame* LoadedObj = UGameplayStatics::LoadGameFromSlot(StashSaveSlot, 0);
	UUWStashSaveGame* StashSave = Cast<UUWStashSaveGame>(LoadedObj);

	if (!StashSave)
	{
		UE_LOG(LogUWInventory, Error, TEXT("Stash: Failed to load save from slot '%s'"), *StashSaveSlot);
		InitializeSlots();
		return false;
	}

	StashItems = StashSave->Items;

	// Ensure we have at least MaxStashSlots
	if (StashItems.Num() < MaxStashSlots)
	{
		StashItems.SetNum(MaxStashSlots);
	}

	UE_LOG(LogUWInventory, Log, TEXT("Stash: Loaded %d items from slot '%s'"),
		GetOccupiedSlots(), *StashSaveSlot);

	// Broadcast changes for UI
	for (int32 i = 0; i < StashItems.Num(); i++)
	{
		if (StashItems[i].IsValid())
		{
			OnStashChanged.Broadcast(this, i);
		}
	}

	return true;
}
