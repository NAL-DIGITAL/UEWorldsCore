// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWContentSelector.h"

TArray<FUWContentEntry> UUWContentSelector::Query(
	const UUWContentPool* Pool,
	const FGameplayTagContainer& RequiredTags,
	const FGameplayTagContainer& ExcludeTags)
{
	TArray<FUWContentEntry> Results;

	if (!Pool)
	{
		return Results;
	}

	for (const FUWContentEntry& Entry : Pool->Entries)
	{
		// Must have ALL required tags
		if (!RequiredTags.IsEmpty() && !Entry.Tags.HasAll(RequiredTags))
		{
			continue;
		}

		// Must have NONE of the excluded tags
		if (!ExcludeTags.IsEmpty() && Entry.Tags.HasAny(ExcludeTags))
		{
			continue;
		}

		Results.Add(Entry);
	}

	return Results;
}

FUWContentEntry UUWContentSelector::SelectRandom(const TArray<FUWContentEntry>& Entries)
{
	if (Entries.IsEmpty())
	{
		return FUWContentEntry();
	}

	// Calculate total weight
	float TotalWeight = 0.0f;
	for (const FUWContentEntry& Entry : Entries)
	{
		TotalWeight += FMath::Max(Entry.Weight, 0.01f);
	}

	// Random roll
	float Roll = FMath::FRandRange(0.0f, TotalWeight);
	float Accumulated = 0.0f;

	for (const FUWContentEntry& Entry : Entries)
	{
		Accumulated += FMath::Max(Entry.Weight, 0.01f);
		if (Roll <= Accumulated)
		{
			return Entry;
		}
	}

	// Fallback (floating point edge case)
	return Entries.Last();
}

TArray<FUWContentEntry> UUWContentSelector::SelectMultiple(
	const TArray<FUWContentEntry>& Entries, int32 Count)
{
	TArray<FUWContentEntry> Results;

	if (Entries.IsEmpty() || Count <= 0)
	{
		return Results;
	}

	// Copy entries for removal-based unique selection
	TArray<FUWContentEntry> Available = Entries;
	const int32 ActualCount = FMath::Min(Count, Available.Num());

	for (int32 i = 0; i < ActualCount; ++i)
	{
		// Weighted random from remaining
		float TotalWeight = 0.0f;
		for (const FUWContentEntry& Entry : Available)
		{
			TotalWeight += FMath::Max(Entry.Weight, 0.01f);
		}

		float Roll = FMath::FRandRange(0.0f, TotalWeight);
		float Accumulated = 0.0f;
		int32 SelectedIndex = Available.Num() - 1;

		for (int32 j = 0; j < Available.Num(); ++j)
		{
			Accumulated += FMath::Max(Available[j].Weight, 0.01f);
			if (Roll <= Accumulated)
			{
				SelectedIndex = j;
				break;
			}
		}

		Results.Add(Available[SelectedIndex]);
		Available.RemoveAt(SelectedIndex);
	}

	return Results;
}
