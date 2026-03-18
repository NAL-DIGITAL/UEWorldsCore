// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Quest/UWQuestGeneratorTypes.h"
#include "UWQuestGeneratorSubsystem.generated.h"

class UUWQuestTemplate;

// ========== Delegates ==========

/** Fired when a new quest is generated and added to available pool */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestGenerated, const FUWGeneratedQuest&, GeneratedQuest);

/** Fired when a quest is accepted (moved from Available to Active) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestAccepted, const FGuid&, QuestId);

/** Fired when all objectives of an active quest are completed */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestCompleted, const FGuid&, QuestId);

/** Fired when a quest fails (time expired or abandoned) */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnQuestFailed, const FGuid&, QuestId);

/** Fired when objective progress is updated */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnObjectiveUpdated, const FGuid&, QuestId, int32, ObjectiveIndex);

/**
 * UUWQuestGeneratorSubsystem — World subsystem for procedural quest generation.
 *
 * Manages a pool of UUWQuestTemplate DataAssets and generates randomized
 * FUWGeneratedQuest instances filtered by world context and player level.
 * Tracks available and active quests, handles objective progress, time limits,
 * and quest lifecycle (accept, complete, fail, abandon).
 *
 * Usage:
 *   1. Register templates via RegisterTemplate()
 *   2. Call RefreshAvailableQuests() with world context & player level
 *   3. Player accepts quests via AcceptQuest()
 *   4. Game systems report progress via UpdateObjectiveProgress()
 *   5. Call TickActiveQuests() each frame (or from a timer) for time limits
 */
UCLASS()
class UWPROGRESSION_API UUWQuestGeneratorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& InCollection) override;
	virtual void Deinitialize() override;

	// ========== Template Registration ==========

	/** Register a quest template for the generation pool */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generator")
	void RegisterTemplate(UUWQuestTemplate* InTemplate);

	/** Unregister a quest template */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generator")
	void UnregisterTemplate(UUWQuestTemplate* InTemplate);

	/** Get all registered templates */
	UFUNCTION(BlueprintPure, Category = "UW|Quest|Generator")
	const TArray<UUWQuestTemplate*>& GetRegisteredTemplates() const;

	// ========== Quest Generation ==========

	/**
	 * Generate a single quest from matching templates.
	 * Filters templates by world context tags, player level, and prerequisite tags.
	 * Randomizes objective counts and selects rewards via weighted random.
	 * @param InWorldContext Tags describing current world state (biome, weather, etc.)
	 * @param InPlayerLevel Current player level for template filtering
	 * @return Generated quest struct. Check IsValid() for success.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generator")
	FUWGeneratedQuest GenerateQuest(const FGameplayTagContainer& InWorldContext, int32 InPlayerLevel);

	/**
	 * Refresh the available quest pool.
	 * Removes completed/failed/expired quests and generates new ones up to MaxAvailableQuests.
	 * @param InWorldContext Tags describing current world state
	 * @param InPlayerLevel Current player level
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generator")
	void RefreshAvailableQuests(const FGameplayTagContainer& InWorldContext, int32 InPlayerLevel);

	// ========== Quest Management ==========

	/**
	 * Accept a quest, moving it from Available to Active.
	 * @param InQuestId The quest GUID to accept
	 * @return True if successfully accepted
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generator")
	bool AcceptQuest(const FGuid& InQuestId);

	/**
	 * Abandon an active quest, marking it as Failed.
	 * @param InQuestId The quest GUID to abandon
	 * @return True if successfully abandoned
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generator")
	bool AbandonQuest(const FGuid& InQuestId);

	// ========== Objective Progress ==========

	/**
	 * Update progress on a matching objective in an active quest.
	 * Finds objectives matching the given type and target tags, increments progress.
	 * Automatically completes the quest if all objectives are done.
	 * @param InQuestId The active quest to update
	 * @param InObjectiveType Objective type tag (e.g. UW.Objective.Kill)
	 * @param InTargetTags Tags of the target (for matching RequiredTargetTags)
	 * @param InAmount Amount to add to progress
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generator")
	void UpdateObjectiveProgress(const FGuid& InQuestId, FGameplayTag InObjectiveType, const FGameplayTagContainer& InTargetTags, int32 InAmount = 1);

	// ========== Time ==========

	/**
	 * Tick all active quests to update time limits.
	 * Fails any quest whose time has expired.
	 * Call this each frame or on a regular timer.
	 * @param InDeltaTime Time elapsed since last tick
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generator")
	void TickActiveQuests(float InDeltaTime);

	// ========== Queries ==========

	/** Get all currently available (not yet accepted) quests */
	UFUNCTION(BlueprintPure, Category = "UW|Quest|Generator")
	TArray<FUWGeneratedQuest> GetAvailableQuests() const;

	/** Get all currently active quests */
	UFUNCTION(BlueprintPure, Category = "UW|Quest|Generator")
	TArray<FUWGeneratedQuest> GetActiveQuests() const;

	/** Find a quest by GUID (searches both available and active pools) */
	UFUNCTION(BlueprintPure, Category = "UW|Quest|Generator")
	bool FindQuest(const FGuid& InQuestId, FUWGeneratedQuest& OutQuest) const;

	/** Get count of available quests */
	UFUNCTION(BlueprintPure, Category = "UW|Quest|Generator")
	int32 GetAvailableQuestCount() const { return AvailableQuests.Num(); }

	/** Get count of active quests */
	UFUNCTION(BlueprintPure, Category = "UW|Quest|Generator")
	int32 GetActiveQuestCount() const { return ActiveQuests.Num(); }

	// ========== Configuration ==========

	/** Maximum number of quests in the available pool */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Quest|Generator", meta = (ClampMin = "1"))
	int32 MaxAvailableQuests = 10;

	// ========== Delegates ==========

	/** Broadcast when a new quest is generated */
	UPROPERTY(BlueprintAssignable, Category = "UW|Quest|Generator|Events")
	FOnQuestGenerated OnQuestGenerated;

	/** Broadcast when a quest is accepted */
	UPROPERTY(BlueprintAssignable, Category = "UW|Quest|Generator|Events")
	FOnQuestAccepted OnQuestAccepted;

	/** Broadcast when a quest is completed */
	UPROPERTY(BlueprintAssignable, Category = "UW|Quest|Generator|Events")
	FOnQuestCompleted OnQuestCompleted;

	/** Broadcast when a quest fails */
	UPROPERTY(BlueprintAssignable, Category = "UW|Quest|Generator|Events")
	FOnQuestFailed OnQuestFailed;

	/** Broadcast when an objective is updated */
	UPROPERTY(BlueprintAssignable, Category = "UW|Quest|Generator|Events")
	FOnObjectiveUpdated OnObjectiveUpdated;

protected:
	/** All registered quest templates */
	UPROPERTY()
	TArray<TObjectPtr<UUWQuestTemplate>> RegisteredTemplates;

	/** Quests waiting to be accepted */
	UPROPERTY()
	TArray<FUWGeneratedQuest> AvailableQuests;

	/** Currently active quests */
	UPROPERTY()
	TArray<FUWGeneratedQuest> ActiveQuests;

	/** Completed quest IDs (for preventing duplicates and prerequisite checking) */
	UPROPERTY()
	TArray<FGuid> CompletedQuestIds;

private:
	/**
	 * Filter registered templates by world context, player level, and prerequisites.
	 * @return Array of templates that match all criteria
	 */
	TArray<UUWQuestTemplate*> FilterTemplates(const FGameplayTagContainer& InWorldContext, int32 InPlayerLevel) const;

	/**
	 * Select rewards from PossibleRewards using weighted random selection.
	 * @param InRewardPool All possible rewards from the template
	 * @param InNumRewards How many rewards to select
	 * @return Selected reward entries with randomized values
	 */
	TArray<FUWRewardEntry> SelectWeightedRewards(const TArray<FUWRewardEntry>& InRewardPool, int32 InNumRewards) const;

	/**
	 * Get difficulty scaling multiplier for XP and reward values.
	 * Maps difficulty tags to numeric multipliers.
	 */
	float GetDifficultyMultiplier(const FGameplayTag& InDifficultyTag) const;

	/**
	 * Format quest name from template, substituting tokens.
	 */
	FText FormatQuestName(const UUWQuestTemplate* InTemplate, const TArray<FUWGeneratedObjective>& InObjectives) const;

	/**
	 * Format quest description from objectives.
	 */
	FText FormatQuestDescription(const FUWGeneratedQuest& InQuest) const;

	/** Find a mutable quest in the available pool */
	FUWGeneratedQuest* FindAvailableQuest(const FGuid& InQuestId);

	/** Find a mutable quest in the active pool */
	FUWGeneratedQuest* FindActiveQuest(const FGuid& InQuestId);

	/** Find a quest in either pool (const version) */
	const FUWGeneratedQuest* FindQuestInternal(const FGuid& InQuestId) const;

	/** Mark quest as completed: move from active, fire delegate */
	void CompleteQuest(FUWGeneratedQuest& InQuest);

	/** Mark quest as failed: move from active, fire delegate */
	void FailQuest(FUWGeneratedQuest& InQuest);

	/** Check if a quest ID already exists in available or active pools */
	bool IsQuestIdInUse(const FGuid& InQuestId) const;
};
