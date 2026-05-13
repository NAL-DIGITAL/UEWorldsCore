// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWAffinityTypes.generated.h"

/**
 * Kind of relationship being tracked.
 * Different kinds may use different decay rates, level brackets, or social interactions.
 */
UENUM(BlueprintType)
enum class EUWRelationshipKind : uint8
{
	/** Romantic relationship — slow to grow, fast to fall apart. */
	Romantic,
	/** Friendship — moderate growth, slow decay. */
	Platonic,
	/** Rivalry — negative affinity dominates, positive interactions still possible. */
	Rival,
	/** Mentor / apprentice — quest-driven progression. */
	Mentor,
	/** Family member — high baseline, hard to lose. */
	Familial
};

/**
 * One bracket in an affinity meter (Stranger / Friend / Lover / etc.).
 * NPC components hold a sorted list of these and resolve the current bracket
 * from the player's current affinity value.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWAffinityLevel
{
	GENERATED_BODY()

	/** Tag identifying this level (UW.Affinity.Level.Friend, etc.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	FName LevelTag;

	/** Minimum value (inclusive) for this bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	int32 MinValue = 0;

	/** Maximum value (inclusive) for this bracket. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	int32 MaxValue = 100;

	/** Player-facing display name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	FText LocalizedName;

	FUWAffinityLevel() = default;
	FUWAffinityLevel(FName InTag, int32 InMin, int32 InMax, const FText& InName)
		: LevelTag(InTag), MinValue(InMin), MaxValue(InMax), LocalizedName(InName) {}

	bool Contains(int32 Value) const { return Value >= MinValue && Value <= MaxValue; }
};

/**
 * Single entry in an NPC's per-player interaction history.
 * Stored so that designers, save systems and dialogue gates can inspect
 * which actions a particular player has taken with this NPC.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWAffinityHistory
{
	GENERATED_BODY()

	/** Tag identifying the action (UW.Affinity.Action.GaveGift, ...). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	FName ActionTag;

	/** Signed delta applied to the affinity meter. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	int32 ValueDelta = 0;

	/** World time the action happened (seconds since level load). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	float Timestamp = 0.0f;

	/** Player-facing description ("Gave a rose", "Insulted the merchant"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	FText Description;

	FUWAffinityHistory() = default;
	FUWAffinityHistory(FName InAction, int32 InDelta, float InTime, const FText& InDesc)
		: ActionTag(InAction), ValueDelta(InDelta), Timestamp(InTime), Description(InDesc) {}
};

/** Save record for a single (NPC, Player) affinity row. */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWAffinitySaveEntry
{
	GENERATED_BODY()

	/** Stable identifier for the player (PlayerState's unique net id string, or PlayerID name). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	FString PlayerKey;

	/** Current affinity value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	int32 Value = 0;

	/** Last time any interaction happened — used for decay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	float LastInteractionTime = 0.0f;

	/** Recent interaction history. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Affinity")
	TArray<FUWAffinityHistory> History;
};
