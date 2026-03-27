// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Quest/UWQuestTypes.h"
#include "UWQuestComponent.generated.h"

class UUWQuest;

/**
 * UWQuestComponent - Manages actor's quests.
 * Tracks active quests, objectives, and completion history.
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent))
class UWPROGRESSION_API UUWQuestComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWQuestComponent();

	// ========== Configuration ==========

	/** Maximum active quests (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Config", meta = (ClampMin = "0"))
	int32 MaxActiveQuests = 20;

	/** Auto-track newly accepted quests? */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Quest|Config")
	bool bAutoTrackNewQuests = true;

	// ========== Quest Management ==========

	/** Accept/start a quest */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Management")
	bool AcceptQuest(UUWQuest* Quest);

	/** Abandon a quest */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Management")
	bool AbandonQuest(UUWQuest* Quest);

	/** Complete a quest (grants rewards) */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Management")
	bool CompleteQuest(UUWQuest* Quest);

	/** Fail a quest */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Management")
	bool FailQuest(UUWQuest* Quest);

	// ========== Objective Progress ==========

	/** Report progress on an objective */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Objectives")
	void ReportObjectiveProgress(UUWQuest* Quest, FName ObjectiveID, int32 Amount = 1);

	/** Set objective progress directly */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Objectives")
	void SetObjectiveProgress(UUWQuest* Quest, FName ObjectiveID, int32 NewCount);

	/** Complete an objective directly */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Objectives")
	void CompleteObjective(UUWQuest* Quest, FName ObjectiveID);

	/** Fail an objective */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Objectives")
	void FailObjective(UUWQuest* Quest, FName ObjectiveID);

	/** Discover a hidden objective */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Objectives")
	void DiscoverObjective(UUWQuest* Quest, FName ObjectiveID);

	// ========== Generic Event Reporting ==========

	/** Report a kill (checks all active kill objectives) */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Events")
	void ReportKill(AActor* KilledActor);

	/** Report item collection */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Events")
	void ReportItemCollected(UUWItem* Item, int32 Count = 1);

	/** Report location reached */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Events")
	void ReportLocationReached(FGameplayTag LocationTag);

	/** Report interaction */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Events")
	void ReportInteraction(AActor* InteractedActor);

	/** Report NPC talk */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Events")
	void ReportTalk(AActor* NPC);

	// ========== State Queries ==========

	/** Get all active quests */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	TArray<FUWQuestInstance> GetActiveQuests() const;

	/** Get all completed quests */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	TArray<UUWQuest*> GetCompletedQuests() const;

	/** Get quest instance */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	FUWQuestInstance GetQuestInstance(UUWQuest* Quest) const;

	/** Get objective progress */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	FUWObjectiveProgress GetObjectiveProgress(UUWQuest* Quest, FName ObjectiveID) const;

	/** Check if quest is active */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	bool IsQuestActive(UUWQuest* Quest) const;

	/** Check if quest is completed */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	bool IsQuestCompleted(UUWQuest* Quest) const;

	/** Check if can accept quest */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	bool CanAcceptQuest(UUWQuest* Quest) const;

	/** Check if quest is ready to turn in */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	bool IsQuestReadyToComplete(UUWQuest* Quest) const;

	/** Get active quest count */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	int32 GetActiveQuestCount() const { return ActiveQuests.Num(); }

	/** Get completed quest IDs (FName array, trivially serializable for saves) */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	const TArray<FName>& GetCompletedQuestIDs() const { return CompletedQuestIDs; }

	/** Get failed quest IDs */
	UFUNCTION(BlueprintPure, Category = "UW Quest|State")
	const TArray<FName>& GetFailedQuestIDs() const { return FailedQuestIDs; }

	/** Restore completed quest IDs from saved data (used during load) */
	void RestoreCompletedQuestIDs(const TArray<FName>& InCompletedIDs) { CompletedQuestIDs = InCompletedIDs; }

	/** Restore failed quest IDs from saved data (used during load) */
	void RestoreFailedQuestIDs(const TArray<FName>& InFailedIDs) { FailedQuestIDs = InFailedIDs; }

	// ========== Tracking ==========

	/** Set tracked quest */
	UFUNCTION(BlueprintCallable, Category = "UW Quest|Tracking")
	void SetTrackedQuest(UUWQuest* Quest);

	/** Get currently tracked quest */
	UFUNCTION(BlueprintPure, Category = "UW Quest|Tracking")
	UUWQuest* GetTrackedQuest() const { return TrackedQuest; }

	// ========== Events ==========

	/** Called when quest state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Quest|Events")
	FUWQuestStateChangedDelegate OnQuestStateChanged;

	/** Called when objective progress changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Quest|Events")
	FUWObjectiveProgressDelegate OnObjectiveProgress;

	/** Called when rewards are granted */
	UPROPERTY(BlueprintAssignable, Category = "UW Quest|Events")
	FUWQuestRewardDelegate OnRewardsGranted;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint events */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Quest|Events", meta = (DisplayName = "On Quest Accepted"))
	void K2_OnQuestAccepted(UUWQuest* Quest);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Quest|Events", meta = (DisplayName = "On Quest Completed"))
	void K2_OnQuestCompleted(UUWQuest* Quest);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Quest|Events", meta = (DisplayName = "On Quest Failed"))
	void K2_OnQuestFailed(UUWQuest* Quest);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Quest|Events", meta = (DisplayName = "On Objective Completed"))
	void K2_OnObjectiveCompleted(UUWQuest* Quest, FName ObjectiveID);

	/** Grant rewards to owner */
	virtual void GrantRewards(const FUWQuestReward& Rewards);

	/** Check if all required objectives are complete */
	bool AreAllRequiredObjectivesComplete(const FUWQuestInstance& Instance) const;

	/** Check if objective prerequisites are met */
	bool AreObjectivePrerequisitesMet(const FUWQuestInstance& Instance, const FUWQuestObjective& Objective) const;

private:
	/** Active quest instances */
	UPROPERTY(ReplicatedUsing = OnRep_ActiveQuests)
	TArray<FUWQuestInstance> ActiveQuests;

	/** Completed quest IDs */
	UPROPERTY(Replicated)
	TArray<FName> CompletedQuestIDs;

	/** Failed quest IDs */
	UPROPERTY(Replicated)
	TArray<FName> FailedQuestIDs;

	/** Currently tracked quest */
	UPROPERTY()
	TObjectPtr<UUWQuest> TrackedQuest;

	/** Quest repeat cooldowns (for repeatable quests) */
	TMap<FName, float> QuestCooldowns;

	UFUNCTION()
	void OnRep_ActiveQuests();

	/** Find quest instance by quest */
	FUWQuestInstance* FindQuestInstance(UUWQuest* Quest);
	const FUWQuestInstance* FindQuestInstance(UUWQuest* Quest) const;

	/** Find objective progress by ID */
	FUWObjectiveProgress* FindObjectiveProgress(FUWQuestInstance& Instance, FName ObjectiveID);
	const FUWObjectiveProgress* FindObjectiveProgress(const FUWQuestInstance& Instance, FName ObjectiveID) const;

	/** Initialize quest instance */
	FUWQuestInstance CreateQuestInstance(UUWQuest* Quest) const;

	/** Update quest timers */
	void UpdateQuestTimers(float DeltaTime);

	/** Check and handle quest auto-completion */
	void CheckQuestCompletion(FUWQuestInstance& Instance);

	/** Notify state change */
	void NotifyStateChanged(UUWQuest* Quest, EUWQuestState NewState);
};
