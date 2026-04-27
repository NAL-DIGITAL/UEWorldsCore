// Copyright NALWorlds Team. All Rights Reserved.

#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "Character/UWCharacter.h"
#include "Net/UnrealNetwork.h"
#include "UWInventory.h"

UUWInventoryComponent::UUWInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UUWInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	InitializeSlots();
}

void UUWInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWInventoryComponent, Slots);
	DOREPLIFETIME(UUWInventoryComponent, EquippedItems);
}

void UUWInventoryComponent::InitializeSlots()
{
	Slots.SetNum(InventorySize);
	for (int32 i = 0; i < InventorySize; i++)
	{
		Slots[i].SlotIndex = i;
	}
}

// ========== State ==========

FUWInventorySlot UUWInventoryComponent::GetSlot(int32 SlotIndex) const
{
	if (Slots.IsValidIndex(SlotIndex))
	{
		return Slots[SlotIndex];
	}
	return FUWInventorySlot();
}

float UUWInventoryComponent::GetCurrentWeight() const
{
	float TotalWeight = 0.0f;
	for (const FUWInventorySlot& Slot : Slots)
	{
		if (Slot.ItemStack.IsValid())
		{
			TotalWeight += Slot.ItemStack.Item->Weight * Slot.ItemStack.Count;
		}
	}
	return TotalWeight;
}

int32 UUWInventoryComponent::GetFreeSlotCount() const
{
	int32 Count = 0;
	for (const FUWInventorySlot& Slot : Slots)
	{
		if (Slot.IsEmpty() && !Slot.bLocked)
		{
			Count++;
		}
	}
	return Count;
}

int32 UUWInventoryComponent::GetItemCount(UUWItem* Item) const
{
	if (!Item)
	{
		return 0;
	}

	int32 TotalCount = 0;
	for (const FUWInventorySlot& Slot : Slots)
	{
		if (Slot.ItemStack.Item == Item)
		{
			TotalCount += Slot.ItemStack.Count;
		}
	}
	return TotalCount;
}

bool UUWInventoryComponent::HasItem(UUWItem* Item, int32 MinCount) const
{
	return GetItemCount(Item) >= MinCount;
}

int32 UUWInventoryComponent::FindItemSlot(UUWItem* Item) const
{
	for (int32 i = 0; i < Slots.Num(); i++)
	{
		if (Slots[i].ItemStack.Item == Item)
		{
			return i;
		}
	}
	return -1;
}

int32 UUWInventoryComponent::FindEmptySlot() const
{
	for (int32 i = 0; i < Slots.Num(); i++)
	{
		if (Slots[i].IsEmpty() && !Slots[i].bLocked)
		{
			return i;
		}
	}
	return -1;
}

int32 UUWInventoryComponent::FindStackableSlot(UUWItem* Item) const
{
	if (!Item || !Item->bStackable)
	{
		return -1;
	}

	for (int32 i = 0; i < Slots.Num(); i++)
	{
		if (Slots[i].ItemStack.Item == Item &&
			Slots[i].ItemStack.Count < Item->MaxStackSize)
		{
			return i;
		}
	}
	return -1;
}

// ========== Operations ==========

bool UUWInventoryComponent::AddItem(UUWItem* Item, int32 Count, int32 PreferredSlot)
{
	if (!Item || Count <= 0)
	{
		return false;
	}

	FUWItemStack Stack;
	Stack.Item = Item;
	Stack.Count = Count;

	if (Item->bHasDurability)
	{
		Stack.Durability = Item->MaxDurability;
		Stack.InstanceID = FGuid::NewGuid();
	}

	return AddItemStack(Stack, PreferredSlot);
}

bool UUWInventoryComponent::AddItemStack(const FUWItemStack& ItemStack, int32 PreferredSlot)
{
	if (!ItemStack.IsValid())
	{
		return false;
	}

	// Authority check: only server should mutate replicated inventory state
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		UE_LOG(LogUWInventory, Warning, TEXT("AddItemStack called on client — ignored (server authority required)"));
		return false;
	}

	// Check weight
	const float AddedWeight = ItemStack.Item->Weight * ItemStack.Count;
	if (!CanAddWeight(AddedWeight))
	{
		UE_LOG(LogUWInventory, Warning, TEXT("Inventory %s: Cannot add %s, weight limit exceeded"),
			*GetOwner()->GetName(), *ItemStack.Item->DisplayName.ToString());
		return false;
	}

	int32 RemainingCount = ItemStack.Count;

	// --- Pre-check: calculate total available capacity BEFORE modifying any slots ---
	// This makes the operation atomic: either all items fit, or nothing changes.
	{
		int32 AvailableCapacity = 0;

		// Capacity from stacking into existing stacks
		if (bAutoStack && ItemStack.Item->bStackable && ItemStack.Durability < 0.0f && ItemStack.CustomData.Num() == 0)
		{
			for (const FUWInventorySlot& Slot : Slots)
			{
				if (Slot.ItemStack.Item == ItemStack.Item &&
					Slot.ItemStack.CanStackWith(ItemStack))
				{
					AvailableCapacity += ItemStack.Item->MaxStackSize - Slot.ItemStack.Count;
				}
			}
		}

		// Capacity from preferred slot
		if (PreferredSlot >= 0 && Slots.IsValidIndex(PreferredSlot))
		{
			const FUWInventorySlot& Slot = Slots[PreferredSlot];
			if (Slot.IsEmpty() && !Slot.bLocked && Slot.CanAcceptItem(ItemStack.Item))
			{
				AvailableCapacity += ItemStack.Item->MaxStackSize;
			}
		}

		// Capacity from empty slots
		for (int32 i = 0; i < Slots.Num(); i++)
		{
			if (i == PreferredSlot) continue; // Already counted above
			const FUWInventorySlot& Slot = Slots[i];
			if (Slot.IsEmpty() && !Slot.bLocked && Slot.CanAcceptItem(ItemStack.Item))
			{
				AvailableCapacity += ItemStack.Item->MaxStackSize;
			}
		}

		if (AvailableCapacity < RemainingCount)
		{
			UE_LOG(LogUWInventory, Warning, TEXT("Inventory %s: No space for %d of %s (available: %d)"),
				*GetOwner()->GetName(), RemainingCount, *ItemStack.Item->DisplayName.ToString(), AvailableCapacity);
			return false;
		}
	}

	// --- Apply: capacity is guaranteed, now modify slots ---

	// Try stacking first if enabled and item is stackable
	if (bAutoStack && ItemStack.Item->bStackable && ItemStack.Durability < 0.0f && ItemStack.CustomData.Num() == 0)
	{
		for (FUWInventorySlot& Slot : Slots)
		{
			if (Slot.ItemStack.Item == ItemStack.Item &&
				Slot.ItemStack.CanStackWith(ItemStack))
			{
				const int32 SpaceInStack = ItemStack.Item->MaxStackSize - Slot.ItemStack.Count;
				const int32 ToAdd = FMath::Min(RemainingCount, SpaceInStack);

				Slot.ItemStack.Count += ToAdd;
				RemainingCount -= ToAdd;
				NotifySlotChanged(Slot.SlotIndex);

				if (RemainingCount <= 0)
				{
					K2_OnItemAdded(ItemStack.Item, ItemStack.Count, Slot.SlotIndex);
					return true;
				}
			}
		}
	}

	// Try preferred slot
	if (PreferredSlot >= 0 && Slots.IsValidIndex(PreferredSlot))
	{
		FUWInventorySlot& Slot = Slots[PreferredSlot];
		if (Slot.IsEmpty() && !Slot.bLocked && Slot.CanAcceptItem(ItemStack.Item))
		{
			Slot.ItemStack = ItemStack;
			Slot.ItemStack.Count = FMath::Min(RemainingCount, ItemStack.Item->MaxStackSize);
			RemainingCount -= Slot.ItemStack.Count;
			NotifySlotChanged(PreferredSlot);

			if (RemainingCount <= 0)
			{
				K2_OnItemAdded(ItemStack.Item, ItemStack.Count, PreferredSlot);
				return true;
			}
		}
	}

	// Fill empty slots that accept this item
	for (int32 i = 0; i < Slots.Num() && RemainingCount > 0; i++)
	{
		FUWInventorySlot& Slot = Slots[i];
		if (!Slot.IsEmpty() || Slot.bLocked || !Slot.CanAcceptItem(ItemStack.Item))
		{
			continue;
		}

		Slot.ItemStack = ItemStack;
		Slot.ItemStack.Count = FMath::Min(RemainingCount, ItemStack.Item->MaxStackSize);
		RemainingCount -= Slot.ItemStack.Count;
		NotifySlotChanged(i);
	}

	K2_OnItemAdded(ItemStack.Item, ItemStack.Count, -1);
	UE_LOG(LogUWInventory, Verbose, TEXT("Inventory %s: Added %d x %s"),
		*GetOwner()->GetName(), ItemStack.Count, *ItemStack.Item->DisplayName.ToString());

	return true;
}

bool UUWInventoryComponent::RemoveItem(UUWItem* Item, int32 Count)
{
	if (!Item || Count <= 0)
	{
		return false;
	}

	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		UE_LOG(LogUWInventory, Warning, TEXT("RemoveItem called on client — ignored"));
		return false;
	}

	if (!HasItem(Item, Count))
	{
		return false;
	}

	int32 RemainingToRemove = Count;

	for (int32 i = Slots.Num() - 1; i >= 0 && RemainingToRemove > 0; i--)
	{
		if (Slots[i].ItemStack.Item == Item)
		{
			const int32 ToRemove = FMath::Min(RemainingToRemove, Slots[i].ItemStack.Count);
			Slots[i].ItemStack.Count -= ToRemove;
			RemainingToRemove -= ToRemove;

			if (Slots[i].ItemStack.Count <= 0)
			{
				Slots[i].ItemStack = FUWItemStack();
			}

			NotifySlotChanged(i);
		}
	}

	K2_OnItemRemoved(Item, Count, -1);
	UE_LOG(LogUWInventory, Verbose, TEXT("Inventory %s: Removed %d x %s"),
		*GetOwner()->GetName(), Count, *Item->DisplayName.ToString());

	return true;
}

bool UUWInventoryComponent::RemoveItemFromSlot(int32 SlotIndex, int32 Count)
{
	if (!Slots.IsValidIndex(SlotIndex))
	{
		return false;
	}

	FUWInventorySlot& Slot = Slots[SlotIndex];
	if (Slot.IsEmpty())
	{
		return false;
	}

	const int32 ToRemove = FMath::Min(Count, Slot.ItemStack.Count);
	UUWItem* Item = Slot.ItemStack.Item;

	Slot.ItemStack.Count -= ToRemove;
	if (Slot.ItemStack.Count <= 0)
	{
		Slot.ItemStack = FUWItemStack();
	}

	NotifySlotChanged(SlotIndex);
	K2_OnItemRemoved(Item, ToRemove, SlotIndex);

	return true;
}

bool UUWInventoryComponent::MoveItem(int32 FromSlot, int32 ToSlot, int32 Count)
{
	if (!Slots.IsValidIndex(FromSlot) || !Slots.IsValidIndex(ToSlot))
	{
		return false;
	}

	if (FromSlot == ToSlot)
	{
		return false;
	}

	FUWInventorySlot& Source = Slots[FromSlot];
	FUWInventorySlot& Dest = Slots[ToSlot];

	if (Source.IsEmpty())
	{
		return false;
	}

	if (Dest.bLocked)
	{
		return false;
	}

	if (!Dest.CanAcceptItem(Source.ItemStack.Item))
	{
		return false;
	}

	const int32 MoveCount = (Count < 0) ? Source.ItemStack.Count : FMath::Min(Count, Source.ItemStack.Count);

	if (Dest.IsEmpty())
	{
		// Move to empty slot
		Dest.ItemStack = Source.ItemStack;
		Dest.ItemStack.Count = MoveCount;
		Source.ItemStack.Count -= MoveCount;

		if (Source.ItemStack.Count <= 0)
		{
			Source.ItemStack = FUWItemStack();
		}
	}
	else if (Dest.ItemStack.CanStackWith(Source.ItemStack))
	{
		// Stack items
		const int32 SpaceInStack = Source.ItemStack.Item->MaxStackSize - Dest.ItemStack.Count;
		const int32 ToMove = FMath::Min(MoveCount, SpaceInStack);

		Dest.ItemStack.Count += ToMove;
		Source.ItemStack.Count -= ToMove;

		if (Source.ItemStack.Count <= 0)
		{
			Source.ItemStack = FUWItemStack();
		}
	}
	else
	{
		return false;
	}

	NotifySlotChanged(FromSlot);
	NotifySlotChanged(ToSlot);

	return true;
}

bool UUWInventoryComponent::SwapSlots(int32 SlotA, int32 SlotB)
{
	if (!Slots.IsValidIndex(SlotA) || !Slots.IsValidIndex(SlotB))
	{
		return false;
	}

	if (SlotA == SlotB)
	{
		return false;
	}

	if (Slots[SlotA].bLocked || Slots[SlotB].bLocked)
	{
		return false;
	}

	// Check if items can go in each slot
	if (!Slots[SlotA].ItemStack.IsValid() || Slots[SlotB].CanAcceptItem(Slots[SlotA].ItemStack.Item))
	{
		if (!Slots[SlotB].ItemStack.IsValid() || Slots[SlotA].CanAcceptItem(Slots[SlotB].ItemStack.Item))
		{
			Swap(Slots[SlotA].ItemStack, Slots[SlotB].ItemStack);
			NotifySlotChanged(SlotA);
			NotifySlotChanged(SlotB);
			return true;
		}
	}

	return false;
}

bool UUWInventoryComponent::SplitStack(int32 SlotIndex, int32 SplitCount, int32 TargetSlot)
{
	if (!Slots.IsValidIndex(SlotIndex))
	{
		return false;
	}

	FUWInventorySlot& Source = Slots[SlotIndex];
	if (Source.IsEmpty() || Source.ItemStack.Count <= 1)
	{
		return false;
	}

	if (SplitCount <= 0 || SplitCount >= Source.ItemStack.Count)
	{
		return false;
	}

	// Find target slot
	int32 Dest = TargetSlot;
	if (Dest < 0)
	{
		Dest = FindEmptySlot();
	}

	if (Dest < 0 || !Slots.IsValidIndex(Dest))
	{
		return false;
	}

	if (!Slots[Dest].IsEmpty())
	{
		return false;
	}

	if (!Slots[Dest].CanAcceptItem(Source.ItemStack.Item))
	{
		return false;
	}

	// Split
	Slots[Dest].ItemStack = Source.ItemStack;
	Slots[Dest].ItemStack.Count = SplitCount;
	Slots[Dest].ItemStack.InstanceID = FGuid::NewGuid(); // New instance for split

	Source.ItemStack.Count -= SplitCount;

	NotifySlotChanged(SlotIndex);
	NotifySlotChanged(Dest);

	return true;
}

void UUWInventoryComponent::ClearSlot(int32 SlotIndex)
{
	if (Slots.IsValidIndex(SlotIndex))
	{
		Slots[SlotIndex].ItemStack = FUWItemStack();
		NotifySlotChanged(SlotIndex);
	}
}

void UUWInventoryComponent::ClearAll()
{
	for (int32 i = 0; i < Slots.Num(); i++)
	{
		if (!Slots[i].bLocked)
		{
			Slots[i].ItemStack = FUWItemStack();
			NotifySlotChanged(i);
		}
	}
}

// ========== Item Usage ==========

bool UUWInventoryComponent::UseItem(int32 SlotIndex)
{
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		UE_LOG(LogUWInventory, Warning, TEXT("UseItem called on client — ignored"));
		return false;
	}

	if (!Slots.IsValidIndex(SlotIndex))
	{
		return false;
	}

	FUWInventorySlot& Slot = Slots[SlotIndex];
	if (Slot.IsEmpty())
	{
		return false;
	}

	UUWItem* Item = Slot.ItemStack.Item;
	if (!Item->bUsable)
	{
		return false;
	}

	// Check cooldown (stores expiry world time, not remaining duration)
	if (const float* CooldownExpiry = ItemCooldowns.Find(Item))
	{
		if (GetWorld()->GetTimeSeconds() < *CooldownExpiry)
		{
			return false;
		}
	}

	// Check can use
	if (!Item->CanUse(GetOwner()))
	{
		return false;
	}

	// Apply effects
	ApplyItemEffects(Item, GetOwner());

	// Consume if needed
	if (Item->bConsumedOnUse)
	{
		Slot.ItemStack.Count--;
		if (Slot.ItemStack.Count <= 0)
		{
			Slot.ItemStack = FUWItemStack();
		}
		NotifySlotChanged(SlotIndex);
	}

	// Set cooldown as absolute expiry time
	if (Item->UseCooldown > 0.0f)
	{
		ItemCooldowns.Add(Item, GetWorld()->GetTimeSeconds() + Item->UseCooldown);
	}

	OnItemUsed.Broadcast(this, Item, GetOwner());
	K2_OnItemUsed(Item);

	UE_LOG(LogUWInventory, Verbose, TEXT("Inventory %s: Used %s"),
		*GetOwner()->GetName(), *Item->DisplayName.ToString());

	return true;
}

bool UUWInventoryComponent::UseItemByType(UUWItem* Item)
{
	const int32 SlotIndex = FindItemSlot(Item);
	if (SlotIndex >= 0)
	{
		return UseItem(SlotIndex);
	}
	return false;
}

void UUWInventoryComponent::ApplyItemEffects(UUWItem* Item, AActor* User)
{
	if (!Item || !User)
	{
		return;
	}

	AUWCharacter* Character = Cast<AUWCharacter>(User);
	if (!Character)
	{
		return;
	}

	for (const FUWItemEffect& Effect : Item->UseEffects)
	{
		if (Effect.TargetMetric.IsNone())
		{
			continue;
		}

		if (Effect.Duration <= 0.0f)
		{
			// Instant effect (Duration -1) or permanent (Duration 0): direct metric modification
			Character->ModifyMetric(Effect.TargetMetric, Effect.Value, nullptr, false);
		}
		else
		{
			// Timed effect: apply as a temporary modifier that auto-expires
			FUWActiveModifier Modifier;
			Modifier.ModifierID = FName(*FString::Printf(TEXT("Use_%s_%s_%f"),
				*Item->ItemID.ToString(), *Effect.TargetMetric.ToString(), GetWorld()->GetTimeSeconds()));
			Modifier.AffectedMetric = Effect.TargetMetric;
			Modifier.ModifierValue = Effect.Value;
			Modifier.TimeRemaining = Effect.Duration;
			Modifier.Source = GetOwner();
			Character->ApplyModifier(Modifier);
		}
	}
}

// ========== Equipment ==========

FUWItemStack UUWInventoryComponent::GetEquippedItem(FGameplayTag SlotTag) const
{
	for (const FUWEquipmentEntry& Entry : EquippedItems)
	{
		if (Entry.SlotTag == SlotTag)
		{
			return Entry.ItemStack;
		}
	}
	return FUWItemStack();
}

bool UUWInventoryComponent::EquipItem(int32 InventorySlot)
{
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		UE_LOG(LogUWInventory, Warning, TEXT("EquipItem called on client — ignored"));
		return false;
	}

	if (!Slots.IsValidIndex(InventorySlot))
	{
		return false;
	}

	FUWInventorySlot& Slot = Slots[InventorySlot];
	if (Slot.IsEmpty())
	{
		return false;
	}

	UUWItem* Item = Slot.ItemStack.Item;
	if (!Item->IsEquippable())
	{
		return false;
	}

	if (!Item->CanEquip(GetOwner()))
	{
		return false;
	}

	const FGameplayTag EquipSlotTag = Item->SlotTag;

	// Unequip current item if any
	if (IsSlotEquipped(EquipSlotTag))
	{
		UnequipItem(EquipSlotTag);
	}

	// Move item to equipment
	FUWItemStack EquipStack = Slot.ItemStack;
	EquipStack.Count = 1;

	EquippedItems.Add(FUWEquipmentEntry(EquipSlotTag, EquipStack));

	// Remove from inventory
	Slot.ItemStack.Count--;
	if (Slot.ItemStack.Count <= 0)
	{
		Slot.ItemStack = FUWItemStack();
	}

	NotifySlotChanged(InventorySlot);
	ApplyEquipmentEffects(Item, true);

	OnItemEquipped.Broadcast(this, Item, EquipSlotTag, true);

	UE_LOG(LogUWInventory, Verbose, TEXT("Inventory %s: Equipped %s to slot %s"),
		*GetOwner()->GetName(), *Item->DisplayName.ToString(), *EquipSlotTag.ToString());

	return true;
}

bool UUWInventoryComponent::UnequipItem(FGameplayTag SlotTag)
{
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		UE_LOG(LogUWInventory, Warning, TEXT("UnequipItem called on client — ignored"));
		return false;
	}

	int32 FoundIndex = -1;
	FUWItemStack EquippedStack;

	for (int32 i = 0; i < EquippedItems.Num(); i++)
	{
		if (EquippedItems[i].SlotTag == SlotTag)
		{
			FoundIndex = i;
			EquippedStack = EquippedItems[i].ItemStack;
			break;
		}
	}

	if (FoundIndex < 0)
	{
		return false;
	}

	UUWItem* Item = EquippedStack.Item;

	// Try to add to inventory
	if (!AddItemStack(EquippedStack))
	{
		UE_LOG(LogUWInventory, Warning, TEXT("Inventory %s: Cannot unequip %s, no space"),
			*GetOwner()->GetName(), *Item->DisplayName.ToString());
		return false;
	}

	EquippedItems.RemoveAt(FoundIndex);
	ApplyEquipmentEffects(Item, false);

	OnItemEquipped.Broadcast(this, Item, SlotTag, false);

	UE_LOG(LogUWInventory, Verbose, TEXT("Inventory %s: Unequipped %s from slot %s"),
		*GetOwner()->GetName(), *Item->DisplayName.ToString(), *SlotTag.ToString());

	return true;
}

bool UUWInventoryComponent::IsSlotEquipped(FGameplayTag SlotTag) const
{
	for (const FUWEquipmentEntry& Entry : EquippedItems)
	{
		if (Entry.SlotTag == SlotTag)
		{
			return true;
		}
	}
	return false;
}

void UUWInventoryComponent::ApplyEquipmentEffects(UUWItem* Item, bool bEquipping)
{
	if (!Item)
	{
		return;
	}

	AUWCharacter* Character = Cast<AUWCharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	for (const FUWItemEffect& Effect : Item->EquipEffects)
	{
		if (!Effect.TargetMetric.IsNone())
		{
			// For equipment, we apply as modifiers, not direct changes
			FUWActiveModifier Modifier;
			Modifier.ModifierID = FName(*FString::Printf(TEXT("Equip_%s_%s"),
				*Item->ItemID.ToString(), *Effect.TargetMetric.ToString()));
			Modifier.AffectedMetric = Effect.TargetMetric;
			Modifier.ModifierValue = Effect.Value;
			Modifier.TimeRemaining = -1.0f; // Permanent while equipped
			Modifier.Source = GetOwner();

			if (bEquipping)
			{
				Character->ApplyModifier(Modifier);
			}
			else
			{
				Character->RemoveModifier(Modifier.ModifierID);
			}
		}
	}
}

// ========== Internal ==========

void UUWInventoryComponent::NotifySlotChanged(int32 SlotIndex)
{
	if (Slots.IsValidIndex(SlotIndex))
	{
		OnInventoryChanged.Broadcast(this, SlotIndex, Slots[SlotIndex].ItemStack);
	}
}

bool UUWInventoryComponent::CanAddWeight(float AdditionalWeight) const
{
	if (MaxWeight <= 0.0f)
	{
		return true;
	}
	return (GetCurrentWeight() + AdditionalWeight) <= MaxWeight;
}

void UUWInventoryComponent::OnRep_Slots()
{
	// Broadcast change events on clients so UI widgets update
	for (int32 i = 0; i < Slots.Num(); i++)
	{
		OnInventoryChanged.Broadcast(this, i, Slots[i].ItemStack);
	}
}

void UUWInventoryComponent::OnRep_Equipment()
{
	// Re-broadcast equipment events on clients so visual bridge and UI update
	for (const FUWEquipmentEntry& Entry : EquippedItems)
	{
		if (Entry.ItemStack.Item)
		{
			OnItemEquipped.Broadcast(this, Entry.ItemStack.Item, Entry.SlotTag, true);
		}
	}
}
