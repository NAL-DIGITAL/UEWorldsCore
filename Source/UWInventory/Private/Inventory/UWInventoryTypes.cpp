// Copyright NALWorlds Team. All Rights Reserved.

#include "Inventory/UWInventoryTypes.h"
#include "Inventory/UWItem.h"

bool FUWItemStack::IsStackable() const
{
	return Item && Item->bStackable;
}

bool FUWItemStack::CanStackWith(const FUWItemStack& Other) const
{
	if (!IsValid() || !Other.IsValid())
	{
		return false;
	}

	if (Item != Other.Item)
	{
		return false;
	}

	if (!Item->bStackable)
	{
		return false;
	}

	// Items with durability or custom data can't stack
	if (Durability >= 0.0f || Other.Durability >= 0.0f)
	{
		return false;
	}

	if (CustomData.Num() > 0 || Other.CustomData.Num() > 0)
	{
		return false;
	}

	return true;
}

bool FUWInventorySlot::CanAcceptItem(const UUWItem* InItem) const
{
	if (!InItem)
	{
		return false;
	}

	if (bLocked)
	{
		return false;
	}

	// Check tag filter
	if (AllowedTags.Num() > 0)
	{
		if (!InItem->ItemTags.HasAny(AllowedTags))
		{
			return false;
		}
	}

	return true;
}
