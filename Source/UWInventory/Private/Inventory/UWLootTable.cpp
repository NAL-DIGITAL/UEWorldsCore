// Copyright NALWorlds Team. All Rights Reserved.

#include "Inventory/UWLootTable.h"
#include "Inventory/UWItem.h"
#include "UWInventory.h"

TArray<FUWItemStack> UUWLootTable::GenerateLoot(int32 Level, float LuckModifier) const
{
	TArray<FUWItemStack> Results;

	TArray<FUWLootEntry> EligibleEntries = GetEligibleEntries(Level);
	if (EligibleEntries.Num() == 0 && SubTables.Num() == 0)
	{
		return Results;
	}

	bool bGuaranteedFulfilled = !bGuaranteedRarity;

	for (int32 i = 0; i < RollCount; ++i)
	{
		// Check drop chance
		if (DropChance < 1.0f && FMath::FRand() > DropChance)
		{
			continue;
		}

		if (EligibleEntries.Num() > 0)
		{
			FUWItemStack Stack = RollOnce(EligibleEntries, LuckModifier);
			if (Stack.IsValid())
			{
				// Check guaranteed rarity — if not yet fulfilled and this doesn't meet it, re-roll once
				if (!bGuaranteedFulfilled && Stack.Item)
				{
					EUWItemRarity ItemRarity = Stack.Item->Rarity;
					if (static_cast<uint8>(ItemRarity) >= static_cast<uint8>(GuaranteedMinRarity))
					{
						bGuaranteedFulfilled = true;
					}
				}

				Results.Add(Stack);
			}
		}
	}

	// If guaranteed rarity wasn't fulfilled, force one roll from matching entries
	if (!bGuaranteedFulfilled && EligibleEntries.Num() > 0)
	{
		TArray<FUWLootEntry> RareEntries;
		for (const FUWLootEntry& Entry : EligibleEntries)
		{
			if (Entry.Item)
			{
				EUWItemRarity Rarity = Entry.bOverrideRarity ? Entry.RarityOverride : Entry.Item->Rarity;
				if (static_cast<uint8>(Rarity) >= static_cast<uint8>(GuaranteedMinRarity))
				{
					RareEntries.Add(Entry);
				}
			}
		}

		if (RareEntries.Num() > 0)
		{
			FUWItemStack Stack = RollOnce(RareEntries, LuckModifier);
			if (Stack.IsValid())
			{
				Results.Add(Stack);
			}
		}
	}

	// Roll sub-tables
	for (const TObjectPtr<UUWLootTable>& SubTable : SubTables)
	{
		if (SubTable)
		{
			TArray<FUWItemStack> SubResults = SubTable->GenerateLoot(Level, LuckModifier);
			Results.Append(SubResults);
		}
	}

	UE_LOG(LogUWInventory, Verbose, TEXT("UWLootTable [%s]: Generated %d items (Level=%d, Luck=%.2f)"),
		*TableName.ToString(), Results.Num(), Level, LuckModifier);

	return Results;
}

FPrimaryAssetId UUWLootTable::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(TEXT("UWLootTable"), GetFName());
}

FUWItemStack UUWLootTable::RollOnce(const TArray<FUWLootEntry>& EligibleEntries, float LuckModifier) const
{
	FUWItemStack Result;

	if (EligibleEntries.Num() == 0)
	{
		return Result;
	}

	// Calculate total weight with luck modifier boosting rarer items
	float TotalWeight = 0.0f;
	TArray<float> CumulativeWeights;
	CumulativeWeights.Reserve(EligibleEntries.Num());

	for (const FUWLootEntry& Entry : EligibleEntries)
	{
		float Weight = Entry.Weight;

		// Luck modifier boosts rarer items (Uncommon+)
		if (LuckModifier > 1.0f && Entry.Item)
		{
			EUWItemRarity Rarity = Entry.bOverrideRarity ? Entry.RarityOverride : Entry.Item->Rarity;
			if (static_cast<uint8>(Rarity) >= static_cast<uint8>(EUWItemRarity::Uncommon))
			{
				Weight *= LuckModifier;
			}
		}

		TotalWeight += Weight;
		CumulativeWeights.Add(TotalWeight);
	}

	if (TotalWeight <= 0.0f)
	{
		return Result;
	}

	// Weighted random selection
	const float Roll = FMath::FRandRange(0.0f, TotalWeight);
	for (int32 i = 0; i < CumulativeWeights.Num(); ++i)
	{
		if (Roll <= CumulativeWeights[i])
		{
			const FUWLootEntry& SelectedEntry = EligibleEntries[i];
			Result.Item = SelectedEntry.Item;
			Result.Count = FMath::RandRange(SelectedEntry.MinCount, SelectedEntry.MaxCount);
			Result.InstanceID = FGuid::NewGuid();
			return Result;
		}
	}

	// Fallback to last entry (floating point edge case)
	const FUWLootEntry& LastEntry = EligibleEntries.Last();
	Result.Item = LastEntry.Item;
	Result.Count = FMath::RandRange(LastEntry.MinCount, LastEntry.MaxCount);
	Result.InstanceID = FGuid::NewGuid();
	return Result;
}

TArray<FUWLootEntry> UUWLootTable::GetEligibleEntries(int32 Level) const
{
	TArray<FUWLootEntry> Eligible;
	for (const FUWLootEntry& Entry : Entries)
	{
		if (Entry.IsEligible(Level))
		{
			Eligible.Add(Entry);
		}
	}
	return Eligible;
}
