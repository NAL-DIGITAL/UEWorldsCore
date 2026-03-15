// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Inventory/UWInventoryTypes.h"
#include "UWLootTable.generated.h"

class UUWItem;

/**
 * FUWLootEntry - Single entry in a loot table.
 * Defines an item, its drop weight, and level range constraints.
 */
USTRUCT(BlueprintType)
struct UWINVENTORY_API FUWLootEntry
{
	GENERATED_BODY()

	/** Item to drop */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Loot")
	TObjectPtr<UUWItem> Item;

	/** Relative weight (higher = more likely). Not a percentage — weights are summed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Loot", meta = (ClampMin = "0.01"))
	float Weight = 1.0f;

	/** Stack count range */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Loot", meta = (ClampMin = "1"))
	int32 MinCount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Loot", meta = (ClampMin = "1"))
	int32 MaxCount = 1;

	/** Minimum player/world level for this entry to be eligible (0 = always) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Loot", meta = (ClampMin = "0"))
	int32 MinLevel = 0;

	/** Maximum level (0 = no cap) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Loot", meta = (ClampMin = "0"))
	int32 MaxLevel = 0;

	/** If set, overrides the item's native rarity for this drop */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Loot")
	bool bOverrideRarity = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Inventory|Loot", meta = (EditCondition = "bOverrideRarity"))
	EUWItemRarity RarityOverride = EUWItemRarity::Common;

	bool IsEligible(int32 Level) const
	{
		if (MinLevel > 0 && Level < MinLevel) return false;
		if (MaxLevel > 0 && Level > MaxLevel) return false;
		return Item != nullptr;
	}
};

/**
 * UWLootTable - Data asset defining a weighted drop table.
 * Used by enemies, chests, quest rewards, and any loot source.
 */
UCLASS(BlueprintType, Blueprintable)
class UWINVENTORY_API UUWLootTable : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Display name for editor/debugging */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Loot")
	FText TableName;

	/** All possible drops */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Loot")
	TArray<FUWLootEntry> Entries;

	/** Number of items to roll (each roll picks one entry) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Loot", meta = (ClampMin = "0"))
	int32 RollCount = 1;

	/** Chance (0..1) that each roll actually produces a drop (1.0 = always) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Loot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropChance = 1.0f;

	/** If set, at least one roll is guaranteed to produce an item of this rarity or higher */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Loot")
	bool bGuaranteedRarity = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Loot", meta = (EditCondition = "bGuaranteedRarity"))
	EUWItemRarity GuaranteedMinRarity = EUWItemRarity::Uncommon;

	/** Additional loot tables to roll (for chaining / sub-tables) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Inventory|Loot")
	TArray<TObjectPtr<UUWLootTable>> SubTables;

	// ========== Generation ==========

	/**
	 * Roll the loot table and return item stacks.
	 * @param Level - Current level for filtering entries (0 = ignore level)
	 * @param LuckModifier - Multiplier on rare item weights (1.0 = normal, >1 = luckier)
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Inventory|Loot")
	TArray<FUWItemStack> GenerateLoot(int32 Level = 0, float LuckModifier = 1.0f) const;

	/** Get primary asset ID */
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

private:
	/** Single roll against the eligible entries */
	FUWItemStack RollOnce(const TArray<FUWLootEntry>& EligibleEntries, float LuckModifier) const;

	/** Filter entries by level */
	TArray<FUWLootEntry> GetEligibleEntries(int32 Level) const;
};
