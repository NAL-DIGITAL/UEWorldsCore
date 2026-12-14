// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Quest/UWQuestTypes.h"
#include "UWQuest.generated.h"

/**
 * UWQuest - Quest definition DataAsset.
 * Defines quest objectives, rewards, and requirements.
 */
UCLASS(BlueprintType, Blueprintable)
class UWPROGRESSION_API UUWQuest : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// ========== Identity ==========

	/** Unique quest ID */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Identity")
	FName QuestID;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Identity")
	FText DisplayName;

	/** Quest description */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Identity", meta = (MultiLine = true))
	FText Description;

	/** Short summary for quest log */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Identity", meta = (MultiLine = true))
	FText Summary;

	/** Quest icon */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Identity")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Quest tags */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Identity")
	FGameplayTagContainer QuestTags;

	// ========== Classification ==========

	/** Quest category */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Classification")
	EUWQuestCategory Category = EUWQuestCategory::Side;

	/** Recommended level (0 = any) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Classification", meta = (ClampMin = "0"))
	int32 RecommendedLevel = 0;

	/** Quest difficulty (1-5) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Classification", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Difficulty = 1;

	/** Is this quest repeatable? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Classification")
	bool bRepeatable = false;

	/** Cooldown between repeats (for daily/weekly quests) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Classification", meta = (EditCondition = "bRepeatable", ClampMin = "0.0"))
	float RepeatCooldown = 0.0f;

	/** Is quest tracked by default? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Classification")
	bool bAutoTrack = true;

	// ========== Requirements ==========

	/** Requirements to start quest */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Requirements")
	FUWQuestRequirement Requirements;

	// ========== Objectives ==========

	/** Quest objectives */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Objectives")
	TArray<FUWQuestObjective> Objectives;

	/** Time limit for entire quest (0 = no limit) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Objectives", meta = (ClampMin = "0.0"))
	float TimeLimit = 0.0f;

	/** If true, quest fails when time runs out */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Objectives", meta = (EditCondition = "TimeLimit > 0"))
	bool bFailOnTimeout = true;

	/** If true, all non-optional objectives must be completed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Objectives")
	bool bRequireAllObjectives = true;

	// ========== Rewards ==========

	/** Rewards for completing quest */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Rewards")
	FUWQuestReward Rewards;

	/** Bonus rewards for completing optional objectives */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Rewards")
	FUWQuestReward BonusRewards;

	// ========== Quest Chain ==========

	/** Previous quest in chain (if any) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Chain")
	TSoftObjectPtr<UUWQuest> PreviousQuest;

	/** Next quest in chain (auto-started on completion) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Chain")
	TSoftObjectPtr<UUWQuest> NextQuest;

	/** Quest giver NPC class (optional) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Chain")
	TSoftClassPtr<AActor> QuestGiver;

	/** Turn-in NPC class (optional, defaults to giver) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Chain")
	TSoftClassPtr<AActor> TurnInNPC;

	// ========== Dialogue ==========

	/** Dialogue when quest is offered */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Dialogue", meta = (MultiLine = true))
	FText OfferDialogue;

	/** Dialogue when quest is accepted */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Dialogue", meta = (MultiLine = true))
	FText AcceptDialogue;

	/** Dialogue when quest is in progress */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Dialogue", meta = (MultiLine = true))
	FText InProgressDialogue;

	/** Dialogue when quest is ready to turn in */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Dialogue", meta = (MultiLine = true))
	FText ReadyDialogue;

	/** Dialogue when quest is completed */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Dialogue", meta = (MultiLine = true))
	FText CompleteDialogue;

	// ========== Functions ==========

	/**
	 * Resolve a quest asset by its QuestID field.
	 *
	 * This is the one place in the plugin that answers "which quest is called
	 * X?". Everything that dispatches quests by name — the job system, the AI
	 * Editor agent commands, save restore — goes through here rather than
	 * growing its own scan; that is what stopped the job system from silently
	 * dispatching nothing (see UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §3).
	 *
	 * Order of resolution:
	 *   1. Quests already in memory (covers PIE, tests, and anything a level
	 *      has loaded), so the common case costs no disk access.
	 *   2. The asset registry, preferring an asset whose file name matches the
	 *      ID before loading the rest to compare their QuestID fields.
	 *
	 * @param InQuestID  QuestID to look for. NAME_None returns null.
	 * @return The matching quest, or null when no asset carries that ID.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Quest")
	static UUWQuest* FindByID(FName InQuestID);

	/** Get primary asset ID for asset registry */
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;

	/** Get objective by ID */
	UFUNCTION(BlueprintPure, Category = "UW Quest")
	FUWQuestObjective GetObjective(FName ObjectiveID) const;

	/** Get total objective count */
	UFUNCTION(BlueprintPure, Category = "UW Quest")
	int32 GetObjectiveCount() const { return Objectives.Num(); }

	/** Get required (non-optional) objective count */
	UFUNCTION(BlueprintPure, Category = "UW Quest")
	int32 GetRequiredObjectiveCount() const;

	/** Check if actor can start this quest */
	UFUNCTION(BlueprintPure, Category = "UW Quest")
	bool CanStart(AActor* Actor) const;

	/** Get category display name */
	UFUNCTION(BlueprintPure, Category = "UW Quest")
	FText GetCategoryName() const;

	/** Get difficulty display (stars, etc.) */
	UFUNCTION(BlueprintPure, Category = "UW Quest")
	FText GetDifficultyText() const;
};
