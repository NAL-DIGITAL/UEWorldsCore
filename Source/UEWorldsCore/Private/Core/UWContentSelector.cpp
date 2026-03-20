// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWContentSelector.h"

TMap<TWeakObjectPtr<const UUWContentPool>, UUWContentSelector::FDeckState> UUWContentSelector::DeckStates;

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

TArray<FUWContentEntry> UUWContentSelector::QueryWithOptional(
	const UUWContentPool* Pool,
	const FGameplayTagContainer& RequiredTags,
	const FGameplayTagContainer& OptionalTags,
	const FGameplayTagContainer& ExcludeTags)
{
	// First get all entries matching required + exclude
	TArray<FUWContentEntry> BaseResults = Query(Pool, RequiredTags, ExcludeTags);

	if (BaseResults.IsEmpty() || OptionalTags.IsEmpty())
	{
		return BaseResults;
	}

	// Filter to entries matching ANY optional tag
	TArray<FUWContentEntry> Preferred;
	for (const FUWContentEntry& Entry : BaseResults)
	{
		if (Entry.Tags.HasAny(OptionalTags))
		{
			Preferred.Add(Entry);
		}
	}

	// If any match optional, return only those; otherwise fall back to all required-matching
	return Preferred.Num() > 0 ? Preferred : BaseResults;
}

FUWContentEntry UUWContentSelector::DrawFromDeck(
	const UUWContentPool* Pool,
	const FGameplayTagContainer& RequiredTags,
	const FGameplayTagContainer& ExcludeTags)
{
	if (!Pool || Pool->Entries.IsEmpty())
	{
		return FUWContentEntry();
	}

	// Build set of valid indices that match the query
	TSet<int32> ValidIndices;
	for (int32 i = 0; i < Pool->Entries.Num(); ++i)
	{
		const FUWContentEntry& Entry = Pool->Entries[i];

		if (!RequiredTags.IsEmpty() && !Entry.Tags.HasAll(RequiredTags))
		{
			continue;
		}
		if (!ExcludeTags.IsEmpty() && Entry.Tags.HasAny(ExcludeTags))
		{
			continue;
		}
		ValidIndices.Add(i);
	}

	if (ValidIndices.IsEmpty())
	{
		return FUWContentEntry();
	}

	TWeakObjectPtr<const UUWContentPool> PoolKey(Pool);
	FDeckState& Deck = DeckStates.FindOrAdd(PoolKey);

	// Check if draw pile has any valid indices
	auto HasValidInDrawPile = [&]() -> bool
	{
		for (int32 Idx : Deck.DrawPile)
		{
			if (ValidIndices.Contains(Idx))
			{
				return true;
			}
		}
		return false;
	};

	// If draw pile is empty or has no valid indices, reshuffle
	if (Deck.DrawPile.IsEmpty() || !HasValidInDrawPile())
	{
		// Move discard back to draw pile
		Deck.DrawPile.Append(Deck.DiscardPile);
		Deck.DiscardPile.Empty();

		// If draw pile is still empty, initialize with all pool indices
		if (Deck.DrawPile.IsEmpty())
		{
			for (int32 i = 0; i < Pool->Entries.Num(); ++i)
			{
				Deck.DrawPile.Add(i);
			}
		}

		// Shuffle the draw pile
		const int32 Num = Deck.DrawPile.Num();
		for (int32 i = Num - 1; i > 0; --i)
		{
			int32 j = FMath::RandRange(0, i);
			Deck.DrawPile.Swap(i, j);
		}
	}

	// Find first valid index in draw pile and draw it
	for (int32 i = 0; i < Deck.DrawPile.Num(); ++i)
	{
		int32 Idx = Deck.DrawPile[i];
		if (ValidIndices.Contains(Idx))
		{
			Deck.DrawPile.RemoveAt(i);
			Deck.DiscardPile.Add(Idx);
			return Pool->Entries[Idx];
		}
	}

	// Should not reach here given the checks above
	return FUWContentEntry();
}

TArray<FUWContentEntry> UUWContentSelector::DrawMultipleFromDeck(
	const UUWContentPool* Pool,
	const FGameplayTagContainer& RequiredTags,
	const FGameplayTagContainer& ExcludeTags,
	int32 Count)
{
	TArray<FUWContentEntry> Results;

	if (!Pool || Count <= 0)
	{
		return Results;
	}

	for (int32 i = 0; i < Count; ++i)
	{
		FUWContentEntry Entry = DrawFromDeck(Pool, RequiredTags, ExcludeTags);
		if (Entry.ClassPath.IsEmpty() && Entry.Asset.IsNull() && Entry.Tags.IsEmpty())
		{
			// Got an empty entry — no more available
			break;
		}
		Results.Add(Entry);
	}

	return Results;
}

void UUWContentSelector::ResetDeck(const UUWContentPool* Pool)
{
	if (!Pool)
	{
		return;
	}

	TWeakObjectPtr<const UUWContentPool> PoolKey(Pool);
	DeckStates.Remove(PoolKey);
}

TArray<FString> UUWContentSelector::ValidatePool(
	const UUWContentPool* Pool,
	const TArray<FGameplayTagContainer>& PossibleQueries)
{
	TArray<FString> Errors;

	if (!Pool)
	{
		Errors.Add(TEXT("Pool is null"));
		return Errors;
	}

	for (int32 i = 0; i < PossibleQueries.Num(); ++i)
	{
		TArray<FUWContentEntry> Results = Query(Pool, PossibleQueries[i], FGameplayTagContainer());
		if (Results.IsEmpty())
		{
			Errors.Add(FString::Printf(TEXT("Query[%d] (%s) returned no results"),
				i, *PossibleQueries[i].ToStringSimple()));
		}
	}

	return Errors;
}
