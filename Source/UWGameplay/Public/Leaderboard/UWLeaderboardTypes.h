// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWLeaderboardTypes.generated.h"

/**
 * Time period for filtering leaderboard queries.
 */
UENUM(BlueprintType)
enum class EUWLeaderboardTimePeriod : uint8
{
	/** All entries ever recorded */
	AllTime,
	/** Entries from the last 24 hours */
	Daily,
	/** Entries from the last 7 days */
	Weekly,
	/** Entries from the current season (90 days) */
	Seasonal
};

/**
 * A single leaderboard entry representing one player's score in one category.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWLeaderboardEntry
{
	GENERATED_BODY()

	/** Display name of the player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	FString PlayerName;

	/** Unique player identifier (platform ID, EOS ID, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	FString PlayerId;

	/** The score value (double to support large values and fractional scores like time) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	double Score = 0.0;

	/** Arbitrary key-value metadata (game mode, character class, weapon used, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	TMap<FString, FString> Metadata;

	/** When this entry was recorded */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	FDateTime Timestamp;

	/** World ID this entry belongs to (empty = global) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	FString WorldId;

	FUWLeaderboardEntry()
		: Timestamp(FDateTime::Now())
	{
	}
};

/**
 * Definition of a leaderboard category.
 * Each category is identified by a gameplay tag (UW.Leaderboard.*).
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWLeaderboardCategory
{
	GENERATED_BODY()

	/** Tag that uniquely identifies this leaderboard (UW.Leaderboard.Score, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	FGameplayTag Tag;

	/** Human-readable name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	FText DisplayName;

	/** If true, higher scores rank better. If false, lower is better (e.g. fastest time). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	bool bHigherIsBetter = true;

	/** Maximum entries stored per board (oldest/worst entries are pruned) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard", meta = (ClampMin = "1"))
	int32 MaxEntries = 1000;

	/** If true, entries are partitioned by WorldId */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Leaderboard")
	bool bPerWorld = false;
};

/**
 * Result of a leaderboard query — an entry plus its computed rank.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWLeaderboardRankedEntry
{
	GENERATED_BODY()

	/** 1-indexed rank (ties share the same rank) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboard")
	int32 Rank = 0;

	/** The underlying entry */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboard")
	FUWLeaderboardEntry Entry;
};
