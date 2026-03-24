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

	// If KnownRecipes is set, only check those; otherwise scan inventory for craftable items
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
		// Scan inventory for items that are themselves craftable and have ingredients available.
		// This means: for each unique item type in inventory that has bCraftable=true,
		// check if its CraftingRecipe ingredients are all present.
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
					if (Item->bCraftable && CanCraft(Item))
					{
						Craftable.Add(Item);
					}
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

	// Authority check: crafting mutates inventory which is server-replicated
	if (GetOwner() && !GetOwner()->HasAuthority())
	{
		UE_LOG(LogUWInventory, Warning, TEXT("CraftItem called on client — ignored"));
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
