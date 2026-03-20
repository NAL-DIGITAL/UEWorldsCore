// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Inventory/UWInventoryTypes.h"
#include "UWItem.generated.h"

/**
 * UWItem - Item definition DataAsset.
 * Defines item properties, effects, and requirements.
 */
UCLASS(BlueprintType, Blueprintable)
class UWINVENTORY_API UUWItem : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ========== Identity ==========

	/** Unique item ID */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Identity")
	FName ItemID;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Identity")
	FText DisplayName;

	/** Item description */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Identity", meta = (MultiLine = true))
	FText Description;

	/** Item icon */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Identity")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Item mesh (for world representation) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Identity")
	TSoftObjectPtr<UStaticMesh> WorldMesh;

	/** Skeletal mesh for equipped visuals on character (ALSXT mesh slots).
	 *  Used only for equippable items. WorldMesh is for pickup/world representation. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Equipment")
	TSoftObjectPtr<USkeletalMesh> EquipmentMesh;

	/** Item tags */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Identity")
	FGameplayTagContainer ItemTags;

	// ========== Classification ==========

	/** Item category */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Classification")
	EUWItemCategory Category = EUWItemCategory::Generic;

	/** Item rarity */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Classification")
	EUWItemRarity Rarity = EUWItemRarity::Common;

	/** Equipment slot tag (for equippable items).
	 *  Empty = not equippable. Use UWTags::Slot_MainHand, Slot_Head, etc. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Classification")
	FGameplayTag SlotTag;

	// ========== Stacking ==========

	/** Can this item be stacked? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Stacking")
	bool bStackable = true;

	/** Maximum stack size */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Stacking", meta = (EditCondition = "bStackable", ClampMin = "1"))
	int32 MaxStackSize = 99;

	// ========== Durability ==========

	/** Does this item have durability? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Durability")
	bool bHasDurability = false;

	/** Maximum durability */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Durability", meta = (EditCondition = "bHasDurability", ClampMin = "1.0"))
	float MaxDurability = 100.0f;

	// ========== Value ==========

	/** Base buy price */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Value", meta = (ClampMin = "0"))
	int32 BuyPrice = 0;

	/** Base sell price */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Value", meta = (ClampMin = "0"))
	int32 SellPrice = 0;

	/** Item weight */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Value", meta = (ClampMin = "0.0"))
	float Weight = 1.0f;

	// ========== Usage ==========

	/** Can this item be used/consumed? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Usage")
	bool bUsable = false;

	/** Is this item consumed on use? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Usage", meta = (EditCondition = "bUsable"))
	bool bConsumedOnUse = true;

	/** Cooldown between uses */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Usage", meta = (EditCondition = "bUsable", ClampMin = "0.0"))
	float UseCooldown = 0.0f;

	/** Effects when used */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Usage", meta = (EditCondition = "bUsable"))
	TArray<FUWItemEffect> UseEffects;

	// ========== Equipment ==========

	/** Effects when equipped */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Equipment")
	TArray<FUWItemEffect> EquipEffects;

	/** Requirements to equip */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Equipment")
	TArray<FUWItemRequirement> EquipRequirements;

	// ========== Crafting ==========

	/** Can this item be crafted? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Crafting")
	bool bCraftable = false;

	/** Items required to craft this */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Item|Crafting", meta = (EditCondition = "bCraftable"))
	TMap<TObjectPtr<UUWItem>, int32> CraftingRecipe;

	// ========== Functions ==========

	/** Get primary asset ID for asset registry */
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Check if item is equippable */
	UFUNCTION(BlueprintPure, Category = "UW Item")
	bool IsEquippable() const { return SlotTag.IsValid(); }

	/** Check if actor meets requirements to use this item */
	UFUNCTION(BlueprintPure, Category = "UW Item")
	bool CanUse(AActor* User) const;

	/** Check if actor meets requirements to equip this item */
	UFUNCTION(BlueprintPure, Category = "UW Item")
	bool CanEquip(AActor* User) const;

	/** Get rarity color */
	UFUNCTION(BlueprintPure, Category = "UW Item")
	FLinearColor GetRarityColor() const;

	/** Get category display name */
	UFUNCTION(BlueprintPure, Category = "UW Item")
	FText GetCategoryName() const;
};
