// Copyright NALWorlds Team. All Rights Reserved.

#include "Inventory/UWItem.h"
#include "Inventory/UWInventoryComponent.h"
#include "Character/UWCharacter.h"

FPrimaryAssetId UUWItem::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("UWItem"), GetFName());
}

bool UUWItem::CanUse(AActor* User) const
{
	if (!bUsable || !User)
	{
		return false;
	}

	// Check requirements against UWCharacter metrics/tags
	AUWCharacter* Character = Cast<AUWCharacter>(User);
	if (!Character)
	{
		return true; // Non-UWCharacter actors can use without requirements
	}

	for (const FUWItemRequirement& Req : EquipRequirements)
	{
		if (!Req.MetricName.IsNone())
		{
			const float CurrentValue = Character->GetMetricValue(Req.MetricName);
			if (CurrentValue < Req.MinValue)
			{
				return false;
			}
		}

		if (Req.RequiredTag.IsValid())
		{
			FGameplayTagContainer CharacterTags;
			Character->GetOwnedGameplayTags(CharacterTags);
			if (!CharacterTags.HasTag(Req.RequiredTag))
			{
				return false;
			}
		}

		if (Req.RequiredItem)
		{
			if (UUWInventoryComponent* InvComp = Character->FindComponentByClass<UUWInventoryComponent>())
			{
				if (!InvComp->HasItem(Req.RequiredItem))
				{
					return false;
				}
			}
		}
	}

	return true;
}

bool UUWItem::CanEquip(AActor* User) const
{
	if (!IsEquippable() || !User)
	{
		return false;
	}

	AUWCharacter* Character = Cast<AUWCharacter>(User);
	if (!Character)
	{
		return true; // Non-UWCharacter actors can equip without requirements
	}

	// Check requirements
	for (const FUWItemRequirement& Req : EquipRequirements)
	{
		if (!Req.MetricName.IsNone())
		{
			const float CurrentValue = Character->GetMetricValue(Req.MetricName);
			if (CurrentValue < Req.MinValue)
			{
				return false;
			}
		}

		if (Req.RequiredTag.IsValid())
		{
			FGameplayTagContainer CharacterTags;
			Character->GetOwnedGameplayTags(CharacterTags);
			if (!CharacterTags.HasTag(Req.RequiredTag))
			{
				return false;
			}
		}

		if (Req.RequiredItem)
		{
			if (UUWInventoryComponent* InvComp = Character->FindComponentByClass<UUWInventoryComponent>())
			{
				if (!InvComp->HasItem(Req.RequiredItem))
				{
					return false;
				}
			}
		}
	}

	return true;
}

FLinearColor UUWItem::GetRarityColor() const
{
	switch (Rarity)
	{
	case EUWItemRarity::Common:
		return FLinearColor(0.7f, 0.7f, 0.7f); // Gray
	case EUWItemRarity::Uncommon:
		return FLinearColor(0.0f, 0.8f, 0.0f); // Green
	case EUWItemRarity::Rare:
		return FLinearColor(0.0f, 0.4f, 1.0f); // Blue
	case EUWItemRarity::Epic:
		return FLinearColor(0.6f, 0.0f, 0.8f); // Purple
	case EUWItemRarity::Legendary:
		return FLinearColor(1.0f, 0.6f, 0.0f); // Orange
	case EUWItemRarity::Unique:
		return FLinearColor(1.0f, 0.84f, 0.0f); // Gold
	default:
		return FLinearColor::White;
	}
}

FText UUWItem::GetCategoryName() const
{
	switch (Category)
	{
	case EUWItemCategory::Generic:
		return NSLOCTEXT("UWItem", "Category_Generic", "Item");
	case EUWItemCategory::Weapon:
		return NSLOCTEXT("UWItem", "Category_Weapon", "Weapon");
	case EUWItemCategory::Armor:
		return NSLOCTEXT("UWItem", "Category_Armor", "Armor");
	case EUWItemCategory::Consumable:
		return NSLOCTEXT("UWItem", "Category_Consumable", "Consumable");
	case EUWItemCategory::Quest:
		return NSLOCTEXT("UWItem", "Category_Quest", "Quest Item");
	case EUWItemCategory::Material:
		return NSLOCTEXT("UWItem", "Category_Material", "Material");
	case EUWItemCategory::Key:
		return NSLOCTEXT("UWItem", "Category_Key", "Key");
	case EUWItemCategory::Currency:
		return NSLOCTEXT("UWItem", "Category_Currency", "Currency");
	case EUWItemCategory::Misc:
		return NSLOCTEXT("UWItem", "Category_Misc", "Miscellaneous");
	default:
		return NSLOCTEXT("UWItem", "Category_Unknown", "Unknown");
	}
}
