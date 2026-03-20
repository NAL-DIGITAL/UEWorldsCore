// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/UWContentPool.h"
#include "UWContentSelector.generated.h"

/**
 * Static utility for tag-based content queries and weighted random selection.
 * Queries content pools using GameplayTag matching (include/exclude).
 * Supports deck-based no-repeat selection and optional tag preference queries.
 */
UCLASS()
class UEWORLDSCORE_API UUWContentSelector : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Select entries matching ALL required tags and NONE of the excluded tags. */
	UFUNCTION(BlueprintCallable, Category = "UW Content")
	static TArray<FUWContentEntry> Query(
		const UUWContentPool* Pool,
		const FGameplayTagContainer& RequiredTags,
		const FGameplayTagContainer& ExcludeTags);

	/** Weighted random selection from a set of entries. Returns invalid entry if empty. */
	UFUNCTION(BlueprintCallable, Category = "UW Content")
	static FUWContentEntry SelectRandom(const TArray<FUWContentEntry>& Entries);

	/** Select N unique random entries (weighted, no duplicates). */
	UFUNCTION(BlueprintCallable, Category = "UW Content")
	static TArray<FUWContentEntry> SelectMultiple(
		const TArray<FUWContentEntry>& Entries, int32 Count);

	/** Query with optional tags: prefer entries matching optional tags, fall back to required-only. */
	UFUNCTION(BlueprintCallable, Category = "UW Content")
	static TArray<FUWContentEntry> QueryWithOptional(
		const UUWContentPool* Pool,
		const FGameplayTagContainer& RequiredTags,
		const FGameplayTagContainer& OptionalTags,
		const FGameplayTagContainer& ExcludeTags);

	/** Draw from a deck (no-repeat until exhausted, then reshuffle). Deck state is per-pool. */
	UFUNCTION(BlueprintCallable, Category = "UW Content")
	static FUWContentEntry DrawFromDeck(
		const UUWContentPool* Pool,
		const FGameplayTagContainer& RequiredTags,
		const FGameplayTagContainer& ExcludeTags);

	/** Draw multiple unique entries from deck. */
	UFUNCTION(BlueprintCallable, Category = "UW Content")
	static TArray<FUWContentEntry> DrawMultipleFromDeck(
		const UUWContentPool* Pool,
		const FGameplayTagContainer& RequiredTags,
		const FGameplayTagContainer& ExcludeTags,
		int32 Count);

	/** Reset deck state for a pool (re-enable all entries). */
	UFUNCTION(BlueprintCallable, Category = "UW Content")
	static void ResetDeck(const UUWContentPool* Pool);

	/** Validate that every possible tag query returns at least one result.
	 *  Returns error strings for unmatched queries. Empty = valid. */
	UFUNCTION(BlueprintCallable, Category = "UW Content")
	static TArray<FString> ValidatePool(
		const UUWContentPool* Pool,
		const TArray<FGameplayTagContainer>& PossibleQueries);

private:
	/** Deck states keyed by pool pointer. DrawPile = shuffled indices, DiscardPile = used indices. */
	struct FDeckState
	{
		TArray<int32> DrawPile;
		TArray<int32> DiscardPile;
	};
	static TMap<TWeakObjectPtr<const UUWContentPool>, FDeckState> DeckStates;
};
