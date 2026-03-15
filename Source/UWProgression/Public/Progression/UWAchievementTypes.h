// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWAchievementTypes.generated.h"

class UUWItem;

/**
 * Achievement rarity / difficulty tier
 */
UENUM(BlueprintType)
enum class EUWAchievementTier : uint8
{
	Bronze,
	Silver,
	Gold,
	Platinum,
	Secret
};

/**
 * FUWAchievement - Achievement definition.
 * Identified by tag, completed by accumulating progress to RequiredCount.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWAchievement
{
	GENERATED_BODY()

	/** Unique achievement identifier tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement")
	FGameplayTag AchievementTag;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement")
	FText DisplayName;

	/** Description (may include progress format like "Kill {0}/{1} enemies") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement", meta = (MultiLine = true))
	FText Description;

	/** Icon */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Tier / rarity */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement")
	EUWAchievementTier Tier = EUWAchievementTier::Bronze;

	/** Tag that triggers progress for this achievement (e.g. UW.Achievement.Trigger.EnemyKill) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement")
	FGameplayTag TriggerTag;

	/** Required count to complete (1 for one-shot achievements) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement", meta = (ClampMin = "1"))
	int32 RequiredCount = 1;

	/** Is this achievement hidden until unlocked? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement")
	bool bHidden = false;

	// ========== Rewards ==========

	/** XP reward on completion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement|Rewards", meta = (ClampMin = "0"))
	int32 XPReward = 0;

	/** Currency reward on completion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement|Rewards", meta = (ClampMin = "0"))
	int32 CurrencyReward = 0;

	/** Item rewards on completion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement|Rewards")
	TMap<TSoftObjectPtr<UUWItem>, int32> ItemRewards;

	/** Tags granted on completion (e.g. cosmetic unlocks) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement|Rewards")
	FGameplayTagContainer GrantedTags;

	/** Point value for score/display purposes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Achievement", meta = (ClampMin = "0"))
	int32 Points = 10;
};

/**
 * FUWAchievementProgress - Runtime state for a single achievement.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWAchievementProgress
{
	GENERATED_BODY()

	/** Achievement tag */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Achievement")
	FGameplayTag AchievementTag;

	/** Current progress count */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Achievement")
	int32 CurrentCount = 0;

	/** Is this achievement completed? */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Achievement")
	bool bCompleted = false;

	/** Timestamp when completed (0 = not completed) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Achievement")
	float CompletedTime = 0.0f;
};

/** Delegate for achievement unlocked */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWAchievementUnlockedDelegate, const FUWAchievement&, Achievement, const FUWAchievementProgress&, Progress);

/** Delegate for achievement progress */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWAchievementProgressDelegate, const FUWAchievement&, Achievement, int32, CurrentCount, int32, RequiredCount);
