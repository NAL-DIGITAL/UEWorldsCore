// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Core/UWContentPool.h"
#include "UWContentSelector.generated.h"

/**
 * Static utility for tag-based content queries and weighted random selection.
 * Queries content pools using GameplayTag matching (include/exclude).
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
};
