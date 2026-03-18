// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Quest/UWQuestTemplate.h"
#include "UWQuestGeneratorTypes.generated.h"

/**
 * Runtime generated objective instance.
 * Created by the quest generator from FUWObjectiveTemplate.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWGeneratedObjective
{
	GENERATED_BODY()

	/** Objective type tag (e.g. UW.Objective.Kill) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FGameplayTag Type;

	/** Description text (formatted from template) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FText Description;

	/** Required count to complete this objective */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated", meta = (ClampMin = "0"))
	int32 RequiredCount = 1;

	/** Current progress count */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated", meta = (ClampMin = "0"))
	int32 CurrentCount = 0;

	/** Tags that targets must have for this objective to progress */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FGameplayTagContainer TargetTags;

	/** Whether this objective is completed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	bool bCompleted = false;

	/** Check if objective is complete based on counts */
	bool IsComplete() const { return bCompleted || (CurrentCount >= RequiredCount); }
};

/**
 * Runtime generated quest instance.
 * Produced by UUWQuestGeneratorSubsystem::GenerateQuest from a UUWQuestTemplate.
 * Contains fully resolved objectives, rewards, and state tracking.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWGeneratedQuest
{
	GENERATED_BODY()

	// ========== Identity ==========

	/** Unique quest instance ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FGuid QuestId;

	/** Display name (formatted from template) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FText QuestName;

	/** Quest description */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FText QuestDescription;

	// ========== Classification ==========

	/** Quest type tag (e.g. UW.Quest.Side) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FGameplayTag QuestType;

	/** Difficulty tag (e.g. UW.QuestDifficulty.Hard) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FGameplayTag DifficultyTag;

	// ========== Objectives ==========

	/** All objectives for this quest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	TArray<FUWGeneratedObjective> Objectives;

	// ========== Rewards ==========

	/** Selected rewards for this quest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	TArray<FUWRewardEntry> Rewards;

	/** Scaled XP reward */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	float XPReward = 0.0f;

	// ========== Time ==========

	/** Time limit in seconds (0 = no time limit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	float TimeLimitSeconds = 0.0f;

	/** Time remaining in seconds (only counts down while Active) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	float TimeRemainingSeconds = 0.0f;

	// ========== State ==========

	/** Current quest state tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generated")
	FGameplayTag CurrentState;

	// ========== Helpers ==========

	/** Check if all objectives are completed */
	bool AreAllObjectivesComplete() const
	{
		for (const FUWGeneratedObjective& Obj : Objectives)
		{
			if (!Obj.IsComplete())
			{
				return false;
			}
		}
		return Objectives.Num() > 0;
	}

	/** Check if this quest is in Active state */
	bool IsActive() const;

	/** Check if this quest is in Available state */
	bool IsAvailable() const;

	/** Check if this quest is in Completed state */
	bool IsCompleted() const;

	/** Check if this quest is in Failed state */
	bool IsFailed() const;

	/** Validate the quest has a valid ID */
	bool IsValid() const { return QuestId.IsValid(); }
};
