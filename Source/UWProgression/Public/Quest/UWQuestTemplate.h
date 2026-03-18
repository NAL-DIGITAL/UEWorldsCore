// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWQuestTemplate.generated.h"

/**
 * Objective template for procedural quest generation.
 * Defines the type, count range, and target requirements for a single objective.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWObjectiveTemplate
{
	GENERATED_BODY()

	/** Objective type tag (e.g. UW.Objective.Kill, UW.Objective.Collect) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FGameplayTag ObjectiveType;

	/** Description format string (e.g. "Defeat {Count} {TargetName}") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FText DescriptionFormat;

	/** Minimum count for this objective */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "1"))
	int32 MinCount = 1;

	/** Maximum count for this objective */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "1"))
	int32 MaxCount = 5;

	/** Tags that must be present on the target (for matching kill/collect targets) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FGameplayTagContainer RequiredTargetTags;
};

/**
 * Reward entry for procedural quest generation.
 * Defines a possible reward with value range and selection weight.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWRewardEntry
{
	GENERATED_BODY()

	/** Reward type tag (e.g. UW.Reward.XP, UW.Reward.Gold) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FGameplayTag RewardType;

	/** Minimum reward value */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "0.0"))
	float MinValue = 10.0f;

	/** Maximum reward value */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "0.0"))
	float MaxValue = 100.0f;

	/** Selection weight for weighted random (higher = more likely) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "0.01"))
	float Weight = 1.0f;
};

/**
 * UUWQuestTemplate - Parameterized quest template DataAsset.
 * Defines the structure, constraints, and rewards for procedurally generated quests.
 * Templates are registered with UUWQuestGeneratorSubsystem and matched against
 * world context and player level to produce FUWGeneratedQuest instances.
 */
UCLASS(BlueprintType, Blueprintable)
class UWPROGRESSION_API UUWQuestTemplate : public UDataAsset
{
	GENERATED_BODY()

public:
	// ========== Identity ==========

	/** Name format with substitution tokens: {Count}, {TargetName}, {Location} */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FText TemplateNameFormat;

	/** Quest type tag (e.g. UW.Quest.Side, UW.Quest.Daily) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FGameplayTag QuestType;

	/** Difficulty tag (e.g. UW.QuestDifficulty.Normal) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FGameplayTag DifficultyTag;

	// ========== Objectives ==========

	/** Objective templates — each will produce one objective in the generated quest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	TArray<FUWObjectiveTemplate> ObjectiveTemplates;

	// ========== Rewards ==========

	/** Pool of possible rewards. Generator selects a subset via weighted random. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	TArray<FUWRewardEntry> PossibleRewards;

	/** Base XP reward before difficulty scaling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "0.0"))
	float BaseXPReward = 100.0f;

	// ========== Constraints ==========

	/** World tags that must be present for this template to be eligible */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FGameplayTagContainer RequiredWorldTags;

	/** Prerequisite quest tags that must have been completed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template")
	FGameplayTagContainer PrerequisiteQuestTags;

	/** Minimum player level for this template (0 = no minimum) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "0"))
	int32 MinPlayerLevel = 0;

	/** Maximum player level for this template (0 = no maximum) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "0"))
	int32 MaxPlayerLevel = 0;

	/** Time limit in seconds (0 = no time limit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Template", meta = (ClampMin = "0.0"))
	float TimeLimitSeconds = 0.0f;
};
