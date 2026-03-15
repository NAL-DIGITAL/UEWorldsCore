// Copyright NALWorlds Team. All Rights Reserved.

#include "Inventory/UWCraftingComponent.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "UWInventory.h"

UUWCraftingComponent::UUWCraftingComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWCraftingComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		InventoryComp = Owner->FindComponentByClass<UUWInventoryComponent>();
		if (!InventoryComp)
		{
			UE_LOG(LogUWInventory, Warning, TEXT("UWCraftingComponent [%s]: No UWInventoryComponent found on owner"),
				*Owner->GetName());
		}
	}
}

bool UUWCraftingComponent::CanCraft(UUWItem* TargetItem, int32 Count) const
{
	if (!TargetItem || !TargetItem->bCraftable || Count <= 0)
	{
		return false;
	}

	if (!InventoryComp)
	{
		return false;
	}

	// Check all ingredients
	for (const auto& Pair : TargetItem->CraftingRecipe)
	{
		UUWItem* Ingredient = Pair.Key;
		const int32 RequiredCount = Pair.Value * Count;

		if (!Ingredient)
		{
			return false;
		}

		if (!InventoryComp->HasItem(Ingredient, RequiredCount))
		{
			return false;
		}
	}

	return true;
}

TMap<UUWItem*, int32> UUWCraftingComponent::GetMissingIngredients(UUWItem* TargetItem, int32 Count) const
{
	TMap<UUWItem*, int32> Missing;

	if (!TargetItem || !TargetItem->bCraftable || Count <= 0 || !InventoryComp)
	{
		return Missing;
	}

	for (const auto& Pair : TargetItem->CraftingRecipe)
	{
		UUWItem* Ingredient = Pair.Key;
		const int32 RequiredCount = Pair.Value * Count;

		if (!Ingredient)
		{
			continue;
		}

		const int32 OwnedCount = InventoryComp->GetItemCount(Ingredient);
		if (OwnedCount < RequiredCount)
		{
			Missing.Add(Ingredient, RequiredCount - OwnedCount);
		}
	}

	return Missing;
}

TArray<UUWItem*> UUWCraftingComponent::GetCraftableItems() const
{
	TArray<UUWItem*> Craftable;

	if (!InventoryComp)
	{
		return Craftable;
	}

	// If KnownRecipes is set, only check those; otherwise check all items in inventory
	if (KnownRecipes.Num() > 0)
	{
		for (const TObjectPtr<UUWItem>& Recipe : KnownRecipes)
		{
			if (Recipe && CanCraft(Recipe))
			{
				Craftable.Add(Recipe);
			}
		}
	}
	else
	{
		// Check items already in inventory that are craftable
		const TArray<FUWInventorySlot>& Slots = InventoryComp->GetSlots();
		TSet<UUWItem*> Checked;

		for (const FUWInventorySlot& Slot : Slots)
		{
			if (!Slot.IsEmpty() && Slot.ItemStack.Item)
			{
				UUWItem* Item = Slot.ItemStack.Item;
				if (!Checked.Contains(Item))
				{
					Checked.Add(Item);
					// Check if this item's recipe ingredients are available
					// (this checks items that could be crafted FROM what we have)
				}
			}
		}
	}

	return Craftable;
}

EUWCraftResult UUWCraftingComponent::CraftItem(UUWItem* TargetItem, int32 Count)
{
	if (!TargetItem)
	{
		return EUWCraftResult::Failed;
	}

	if (!TargetItem->bCraftable)
	{
		OnCraftCompleted.Broadcast(TargetItem, Count, EUWCraftResult::NotCraftable);
		K2_OnCraftCompleted(TargetItem, Count, EUWCraftResult::NotCraftable);
		return EUWCraftResult::NotCraftable;
	}

	if (!IsCooldownReady())
	{
		OnCraftCompleted.Broadcast(TargetItem, Count, EUWCraftResult::OnCooldown);
		K2_OnCraftCompleted(TargetItem, Count, EUWCraftResult::OnCooldown);
		return EUWCraftResult::OnCooldown;
	}

	if (!CanCraft(TargetItem, Count))
	{
		OnCraftCompleted.Broadcast(TargetItem, Count, EUWCraftResult::MissingIngredients);
		K2_OnCraftCompleted(TargetItem, Count, EUWCraftResult::MissingIngredients);
		return EUWCraftResult::MissingIngredients;
	}

	// Check if inventory has space for the result
	if (InventoryComp->GetFreeSlotCount() == 0 && !InventoryComp->HasItem(TargetItem))
	{
		OnCraftCompleted.Broadcast(TargetItem, Count, EUWCraftResult::InventoryFull);
		K2_OnCraftCompleted(TargetItem, Count, EUWCraftResult::InventoryFull);
		return EUWCraftResult::InventoryFull;
	}

	// Consume ingredients
	for (const auto& Pair : TargetItem->CraftingRecipe)
	{
		UUWItem* Ingredient = Pair.Key;
		const int32 RequiredCount = Pair.Value * Count;

		if (!InventoryComp->RemoveItem(Ingredient, RequiredCount))
		{
			// Should not happen since CanCraft passed, but safety check
			UE_LOG(LogUWInventory, Error, TEXT("UWCraftingComponent: Failed to remove ingredient %s during crafting"),
				*Ingredient->GetName());
			OnCraftCompleted.Broadcast(TargetItem, Count, EUWCraftResult::Failed);
			K2_OnCraftCompleted(TargetItem, Count, EUWCraftResult::Failed);
			return EUWCraftResult::Failed;
		}
	}

	// Add crafted item
	const bool bAdded = InventoryComp->AddItem(TargetItem, Count);
	if (!bAdded)
	{
		UE_LOG(LogUWInventory, Error, TEXT("UWCraftingComponent: Failed to add crafted item %s to inventory"),
			*TargetItem->GetName());
		OnCraftCompleted.Broadcast(TargetItem, Count, EUWCraftResult::InventoryFull);
		K2_OnCraftCompleted(TargetItem, Count, EUWCraftResult::InventoryFull);
		return EUWCraftResult::InventoryFull;
	}

	LastCraftTime = GetWorld()->GetTimeSeconds();

	UE_LOG(LogUWInventory, Log, TEXT("UWCraftingComponent [%s]: Crafted %d x %s"),
		*GetOwner()->GetName(), Count, *TargetItem->DisplayName.ToString());

	OnCraftCompleted.Broadcast(TargetItem, Count, EUWCraftResult::Success);
	K2_OnCraftCompleted(TargetItem, Count, EUWCraftResult::Success);
	return EUWCraftResult::Success;
}

bool UUWCraftingComponent::IsCooldownReady() const
{
	if (CraftCooldown <= 0.0f)
	{
		return true;
	}

	return (GetWorld()->GetTimeSeconds() - LastCraftTime) >= CraftCooldown;
}
