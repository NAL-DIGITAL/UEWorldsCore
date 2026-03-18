// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Dialogue/UWDialogueTypes.h"
#include "UWDialogueSubsystem.generated.h"

class UUWDialogueTree;
class UUWDialogueComponent;

/**
 * UUWDialogueSubsystem - World subsystem managing all active dialogue conversations.
 *
 * Responsibilities:
 * - Track active conversations per player (prevent simultaneous conversations).
 * - Evaluate dialogue conditions against real game systems (quests, inventory, opinions).
 * - Execute dialogue effects (grant items, start quests, modify opinions, broadcast signals).
 * - Maintain conversation history for quest/AI integration.
 * - Provide a central point for AI NPC dynamic dialogue injection.
 *
 * This is a UWorldSubsystem (one per UWorld), not a GameInstance subsystem,
 * because dialogue conversations are world-scoped.
 */
UCLASS()
class UWSOCIAL_API UUWDialogueSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Get subsystem from world context */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue", meta = (WorldContext = "WorldContextObject"))
	static UUWDialogueSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Conversation Management ==========

	/** Register a new active conversation. Called by UUWDialogueComponent. */
	FGuid RegisterConversation(UUWDialogueTree* Tree, AActor* NPCActor, AActor* PlayerActor, FName StartNodeID);

	/** Unregister a conversation. Called when dialogue ends. */
	void UnregisterConversation(AActor* PlayerActor);

	/** Get the active conversation for a player (nullptr if not in conversation) */
	FUWActiveConversation* GetActiveConversation(AActor* PlayerActor);
	const FUWActiveConversation* GetActiveConversation(AActor* PlayerActor) const;

	/** Is the given player currently in any conversation? */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	bool IsPlayerInConversation(AActor* PlayerActor) const;

	/** Get the NPC the player is talking to (nullptr if not in conversation) */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	AActor* GetConversationPartner(AActor* PlayerActor) const;

	/** Update the current node for a player's conversation */
	void SetCurrentNode(AActor* PlayerActor, FName NodeID);

	// ========== Condition Evaluation ==========

	/** Evaluate a single condition against the player/NPC context.
	 *  Checks real game systems: quest component, inventory, opinion, tags, flags. */
	bool EvaluateCondition(const FUWDialogueCondition& Condition, AActor* NPCActor, AActor* PlayerActor, const TSet<FName>& DialogueFlags) const;

	/** Evaluate an array of conditions (all must pass = AND logic) */
	bool EvaluateConditions(const TArray<FUWDialogueCondition>& Conditions, AActor* NPCActor, AActor* PlayerActor, const TSet<FName>& DialogueFlags) const;

	/** Blueprint-friendly condition check (uses active conversation flags for the player) */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|Conditions")
	bool EvaluateDialogueCondition(const FUWDialogueCondition& Condition, AActor* NPCActor, AActor* PlayerActor) const;

	// ========== Effect Execution ==========

	/** Execute a single dialogue effect against the player/NPC context.
	 *  Calls real game systems: quest component, inventory, opinion, signals. */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue|Effects")
	void ExecuteEffect(const FUWDialogueEffect& Effect, AActor* NPCActor, AActor* PlayerActor, const FGuid& ConversationID);

	/** Execute an array of effects */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue|Effects")
	void ExecuteEffects(const TArray<FUWDialogueEffect>& Effects, AActor* NPCActor, AActor* PlayerActor, const FGuid& ConversationID);

	// ========== History ==========

	/** Get conversation history for a player (most recent first) */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|History")
	TArray<FUWDialogueHistoryEntry> GetConversationHistory(AActor* PlayerActor) const;

	/** Check if a player has completed a specific dialogue tree */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|History")
	bool HasCompletedDialogue(AActor* PlayerActor, UUWDialogueTree* Tree) const;

	/** Get the number of times a player has completed a specific dialogue tree */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|History")
	int32 GetDialogueCompletionCount(AActor* PlayerActor, UUWDialogueTree* Tree) const;

	/** Record a conversation in history. Called when dialogue ends. */
	void RecordConversationHistory(const FUWActiveConversation& Conversation);

	// ========== Global Events ==========

	/** Fired when any dialogue starts in the world */
	UPROPERTY(BlueprintAssignable, Category = "UW Dialogue|Events")
	FUWOnDialogueStarted OnAnyDialogueStarted;

	/** Fired when any dialogue ends in the world */
	UPROPERTY(BlueprintAssignable, Category = "UW Dialogue|Events")
	FUWOnDialogueEnded OnAnyDialogueEnded;

	// ========== Configuration ==========

	/** Maximum conversation history entries per player */
	UPROPERTY(EditAnywhere, Category = "UW Dialogue|Config")
	int32 MaxHistoryPerPlayer = 50;

	/** Maximum simultaneous conversations in the world */
	UPROPERTY(EditAnywhere, Category = "UW Dialogue|Config")
	int32 MaxSimultaneousConversations = 32;

private:
	/** Active conversations keyed by player unique ID string */
	TMap<FString, FUWActiveConversation> ActiveConversations;

	/** Conversation history keyed by player unique ID string */
	TMap<FString, TArray<FUWDialogueHistoryEntry>> ConversationHistory;

	/** Get a stable player key for map lookups */
	static FString GetPlayerKey(AActor* PlayerActor);

	// Internal condition evaluation helpers
	bool EvaluateCondition_HasGameplayTag(const FUWDialogueCondition& Condition, AActor* PlayerActor) const;
	bool EvaluateCondition_QuestState(const FUWDialogueCondition& Condition, AActor* PlayerActor) const;
	bool EvaluateCondition_HasItem(const FUWDialogueCondition& Condition, AActor* PlayerActor) const;
	bool EvaluateCondition_Opinion(const FUWDialogueCondition& Condition, AActor* NPCActor, AActor* PlayerActor, bool bAbove) const;
	bool EvaluateCondition_DialogueFlag(const FUWDialogueCondition& Condition, const TSet<FName>& DialogueFlags) const;
	bool EvaluateCondition_NPCHasTag(const FUWDialogueCondition& Condition, AActor* NPCActor) const;

	// Internal effect execution helpers
	void ExecuteEffect_Quest(const FUWDialogueEffect& Effect, AActor* PlayerActor, bool bStart) const;
	void ExecuteEffect_Item(const FUWDialogueEffect& Effect, AActor* PlayerActor, bool bGrant) const;
	void ExecuteEffect_ModifyOpinion(const FUWDialogueEffect& Effect, AActor* NPCActor, AActor* PlayerActor) const;
	void ExecuteEffect_Tag(const FUWDialogueEffect& Effect, AActor* PlayerActor, bool bGrant) const;
	void ExecuteEffect_DialogueFlag(const FUWDialogueEffect& Effect, AActor* PlayerActor, const FGuid& ConversationID, bool bSet);
	void ExecuteEffect_BroadcastSignal(const FUWDialogueEffect& Effect, AActor* NPCActor) const;
	void ExecuteEffect_ApplyOpinionEvent(const FUWDialogueEffect& Effect, AActor* NPCActor, AActor* PlayerActor) const;
};
