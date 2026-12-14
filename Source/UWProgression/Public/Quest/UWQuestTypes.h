// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWQuestTypes.generated.h"

class UUWQuest;
class UUWItem;
class UUWQuestComponent;

/**
 * Quest state
 */
UENUM(BlueprintType)
enum class EUWQuestState : uint8
{
	/** Quest not started */
	NotStarted,
	/** Quest is active */
	Active,
	/** Quest completed successfully */
	Completed,
	/** Quest failed */
	Failed,
	/** Quest abandoned by player */
	Abandoned
};

/**
 * Objective type
 */
UENUM(BlueprintType)
enum class EUWObjectiveType : uint8
{
	/** Collect/gather items */
	Collect,
	/** Kill/defeat targets */
	Kill,
	/** Talk to NPC */
	Talk,
	/** Reach location/zone */
	Location,
	/** Interact with object */
	Interact,
	/** Escort/protect target */
	Escort,
	/** Survive for time */
	Survive,
	/** Custom objective */
	Custom
};

/**
 * Quest category
 */
UENUM(BlueprintType)
enum class EUWQuestCategory : uint8
{
	/** Main story quest */
	Main,
	/** Side quest */
	Side,
	/** Daily repeatable */
	Daily,
	/** Weekly repeatable */
	Weekly,
	/** World event */
	Event,
	/** Hidden/discovery quest */
	Hidden
};

/**
 * Quest objective definition
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWQuestObjective
{
	GENERATED_BODY()

	/** Unique objective ID within quest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName ObjectiveID;

	/** Objective type */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EUWObjectiveType Type = EUWObjectiveType::Custom;

	/** Display text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FText Description;

	/** Target count required */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1"))
	int32 RequiredCount = 1;

	/** Target class (for Kill/Interact objectives) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftClassPtr<AActor> TargetClass;

	/** Target item (for Collect objectives) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UUWItem> TargetItem;

	/** Target zone/location tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTag TargetLocation;

	/** Target actor tags (alternative to class) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer TargetTags;

	/** If true, objective is optional */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bOptional = false;

	/** If true, objective is hidden until discovered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bHidden = false;

	/** Time limit for this objective (0 = no limit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0"))
	float TimeLimit = 0.0f;

	/** Objectives that must be completed before this one */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FName> Prerequisites;
};

/**
 * Quest objective progress (runtime)
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWObjectiveProgress
{
	GENERATED_BODY()

	/** Objective ID */
	UPROPERTY(BlueprintReadOnly)
	FName ObjectiveID;

	/** Current progress count */
	UPROPERTY(BlueprintReadOnly)
	int32 CurrentCount = 0;

	/** Is objective completed? */
	UPROPERTY(BlueprintReadOnly)
	bool bCompleted = false;

	/** Is objective failed? */
	UPROPERTY(BlueprintReadOnly)
	bool bFailed = false;

	/** Is objective discovered (for hidden objectives)? */
	UPROPERTY(BlueprintReadOnly)
	bool bDiscovered = true;

	/** Time remaining (for timed objectives) */
	UPROPERTY(BlueprintReadOnly)
	float TimeRemaining = 0.0f;
};

/**
 * Quest reward
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWQuestReward
{
	GENERATED_BODY()

	/** Experience points */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	int32 Experience = 0;

	/** Currency amount */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	int32 Currency = 0;

	/** Item rewards */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<TSoftObjectPtr<UUWItem>, int32> Items;

	/** Metric modifications (e.g., reputation) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FName, float> MetricRewards;

	/** Tags to grant on completion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer GrantedTags;

	/** Quests to unlock on completion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<TSoftObjectPtr<UUWQuest>> UnlockedQuests;
};

/**
 * Quest instance (runtime state)
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWQuestInstance
{
	GENERATED_BODY()

	/** Quest definition */
	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<UUWQuest> Quest;

	/** Current state */
	UPROPERTY(BlueprintReadOnly)
	EUWQuestState State = EUWQuestState::NotStarted;

	/** Objective progress */
	UPROPERTY(BlueprintReadOnly)
	TArray<FUWObjectiveProgress> Objectives;

	/** Time quest was started */
	UPROPERTY(BlueprintReadOnly)
	float StartTime = 0.0f;

	/** Time remaining (for timed quests) */
	UPROPERTY(BlueprintReadOnly)
	float TimeRemaining = 0.0f;

	/** Current stage (for multi-stage quests) */
	UPROPERTY(BlueprintReadOnly)
	int32 CurrentStage = 0;

	bool IsActive() const { return State == EUWQuestState::Active; }
	bool IsCompleted() const { return State == EUWQuestState::Completed; }
	bool IsFailed() const { return State == EUWQuestState::Failed; }
};

/**
 * Quest requirement
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWQuestRequirement
{
	GENERATED_BODY()

	/** Required player level/metric */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName RequiredMetric;

	/** Minimum metric value */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MinValue = 0.0f;

	/** Required tags */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer RequiredTags;

	/** Quests that must be completed first */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<TSoftObjectPtr<UUWQuest>> RequiredQuests;

	/** Required items (keys, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<TSoftObjectPtr<UUWItem>> RequiredItems;
};

/** Delegate for quest state changes */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWQuestStateChangedDelegate, UUWQuestComponent*, QuestComponent, UUWQuest*, Quest, EUWQuestState, NewState);

/** Delegate for objective progress */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FUWObjectiveProgressDelegate, UUWQuestComponent*, QuestComponent, UUWQuest*, Quest, FName, ObjectiveID, int32, NewCount);

/** Delegate for quest rewards */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWQuestRewardDelegate, UUWQuestComponent*, QuestComponent, const FUWQuestReward&, Reward);

// ========== Quest Generation Types — removed 2026-09-08 (wave D3) ==========
//
// EUWQuestObjectiveType, FUWQuestObjectiveTemplate, UUWQuestData and
// UUWQuestTemplateData lived here and were referenced by nothing: no C++ call
// site outside this header, and no .uasset or .umap in Content or in any
// plugin. They were a second, abandoned attempt at procedural quest data,
// sitting alongside the live one. EUWQuestObjectiveType even documented itself
// as "maps to EUWObjectiveType" — a duplicate enum by its own admission.
//
// The live model is:
//   - authoring:  FUWQuestGenTemplate + UUWQuestTemplateLibrary (QuestGen/)
//   - generation: UUWQuestGenSubsystem -> FUWGenQuest
//   - runtime:    UUWQuest + UUWQuestComponent (this file, above)
//
// UUWQuestTemplate (Quest/UWQuestTemplate.h) went with them for the same reason.
// See UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §2.
