// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWSeasonTypes.generated.h"

/**
 * Season reward track — free or premium.
 */
UENUM(BlueprintType)
enum class EUWSeasonRewardTrack : uint8
{
	Free,
	Premium
};

/**
 * Season lifecycle state.
 */
UENUM(BlueprintType)
enum class EUWSeasonState : uint8
{
	Upcoming,       // Not yet started
	Active,         // Currently running
	Ending,         // Less than 24 hours remaining
	Completed,      // Ended normally
	Expired         // Grace period over, rewards no longer claimable
};

/**
 * FUWSeasonReward - A single reward within a season pass tier.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWSeasonReward
{
	GENERATED_BODY()

	/** Which tier unlocks this reward (1-based) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards", meta = (ClampMin = "1"))
	int32 Tier = 1;

	/** Free or Premium track */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards")
	EUWSeasonRewardTrack Track = EUWSeasonRewardTrack::Free;

	/** Inventory item or currency ID to grant */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards")
	FName RewardItemID;

	/** Quantity of item/currency to grant */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards", meta = (ClampMin = "1"))
	int32 RewardAmount = 1;

	/** Tags for special rewards (titles, emotes, cosmetics) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards")
	FGameplayTagContainer RewardTags;

	/** Display name shown in the UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards")
	FText DisplayName;

	/** Description shown in the UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards", meta = (MultiLine = true))
	FText Description;

	/** Icon texture */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards")
	TSoftObjectPtr<UTexture2D> Icon;

	/** If true, this reward is exclusive to this season and will not return */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards")
	bool bIsExclusive = false;
};

/**
 * FUWSeasonChallenge - A challenge that grants season XP when completed.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWSeasonChallenge
{
	GENERATED_BODY()

	/** Unique challenge identifier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges")
	FName ChallengeID;

	/** Display title */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges")
	FText Title;

	/** Description */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges", meta = (MultiLine = true))
	FText Description;

	/** Season XP awarded on completion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges", meta = (ClampMin = "0"))
	int32 XPReward = 100;

	/** GameplayTag that triggers progress for this challenge */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges")
	FGameplayTag ConditionTag;

	/** How many times the condition must be met */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges", meta = (ClampMin = "1"))
	int32 RequiredCount = 1;

	/** Weekly challenge (true) vs daily challenge (false) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges")
	bool bIsWeekly = false;

	/** Only available to premium pass holders */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges")
	bool bIsPremiumOnly = false;

	/** Hours from season start when this challenge expires (0 = lasts the entire season) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges", meta = (ClampMin = "0"))
	float ExpirationOffset = 0.0f;
};

/**
 * FUWSeasonChallengeProgress - Runtime progress for a single challenge.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWSeasonChallengeProgress
{
	GENERATED_BODY()

	/** Challenge ID this tracks */
	UPROPERTY(BlueprintReadOnly, Category = "UW Season|Challenges")
	FName ChallengeID;

	/** Current progress count */
	UPROPERTY(BlueprintReadOnly, Category = "UW Season|Challenges")
	int32 CurrentCount = 0;

	/** Whether this challenge has been completed */
	UPROPERTY(BlueprintReadOnly, Category = "UW Season|Challenges")
	bool bCompleted = false;
};

/**
 * FUWSeasonDefinition - Full season definition (data-driven).
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWSeasonDefinition
{
	GENERATED_BODY()

	/** Unique season identifier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Definition")
	FName SeasonID;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Definition")
	FText SeasonName;

	/** Sequential season number */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Definition", meta = (ClampMin = "1"))
	int32 SeasonNumber = 1;

	/** Description shown in UI / marketing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Definition", meta = (MultiLine = true))
	FText Description;

	/** UTC start date */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Definition")
	FDateTime StartDate;

	/** UTC end date */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Definition")
	FDateTime EndDate;

	/** Maximum tier (typically 100) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Definition", meta = (ClampMin = "1"))
	int32 MaxTier = 100;

	/** XP required per tier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Definition", meta = (ClampMin = "1"))
	int32 XPPerTier = 1000;

	/** Free track rewards */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards")
	TArray<FUWSeasonReward> FreeRewards;

	/** Premium track rewards */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Rewards")
	TArray<FUWSeasonReward> PremiumRewards;

	/** Challenges available during this season */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Challenges")
	TArray<FUWSeasonChallenge> Challenges;

	/** Whether this season offers a premium track at all */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Definition")
	bool bHasPremiumTrack = true;

	// --- Helpers ---

	/** Compute the current season state based on UTC time */
	EUWSeasonState GetState() const
	{
		const FDateTime Now = FDateTime::UtcNow();
		if (Now < StartDate)
		{
			return EUWSeasonState::Upcoming;
		}
		if (Now > EndDate)
		{
			// 7-day grace period after end for claiming rewards
			if ((Now - EndDate).GetTotalDays() > 7.0)
			{
				return EUWSeasonState::Expired;
			}
			return EUWSeasonState::Completed;
		}
		if ((EndDate - Now).GetTotalHours() < 24.0)
		{
			return EUWSeasonState::Ending;
		}
		return EUWSeasonState::Active;
	}

	/** Get time remaining until season ends (zero if already ended) */
	FTimespan GetTimeRemaining() const
	{
		const FDateTime Now = FDateTime::UtcNow();
		if (Now >= EndDate)
		{
			return FTimespan::Zero();
		}
		return EndDate - Now;
	}

	/** Get the tier for a given XP total */
	int32 GetTierForXP(int32 TotalXP) const
	{
		if (XPPerTier <= 0)
		{
			return 0;
		}
		return FMath::Clamp(TotalXP / XPPerTier, 0, MaxTier);
	}

	/** Get the XP required to reach a specific tier */
	int32 GetXPForTier(int32 Tier) const
	{
		return Tier * XPPerTier;
	}
};

/**
 * FUWPlayerSeasonProgress - Per-player runtime season state.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWPlayerSeasonProgress
{
	GENERATED_BODY()

	/** Total season XP accumulated */
	UPROPERTY(BlueprintReadOnly, Category = "UW Season|Progress")
	int32 CurrentXP = 0;

	/** Derived current tier (cached, recalculated on XP change) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Season|Progress")
	int32 CurrentTier = 0;

	/** Whether this player owns the premium pass */
	UPROPERTY(BlueprintReadOnly, Category = "UW Season|Progress")
	bool bHasPremium = false;

	/** Set of claimed reward keys (encoded as "Tier_Track", e.g. "5_Free") */
	UPROPERTY(BlueprintReadOnly, Category = "UW Season|Progress")
	TSet<FString> ClaimedRewards;

	/** Per-challenge progress */
	UPROPERTY(BlueprintReadOnly, Category = "UW Season|Progress")
	TMap<FName, FUWSeasonChallengeProgress> ChallengeProgress;

	/** Accumulator for passive XP (fractional seconds of playtime not yet converted) */
	UPROPERTY()
	float PlaytimeAccumulator = 0.0f;
};

// --- Delegates ---

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnSeasonTierUp, const FString&, PlayerID, int32, NewTier);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnSeasonChallengeCompleted, const FString&, PlayerID, FName, ChallengeID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnSeasonRewardClaimed, const FString&, PlayerID, const FUWSeasonReward&, Reward);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnSeasonEnded, FName, SeasonID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnSeasonPremiumUnlocked, const FString&, PlayerID);
