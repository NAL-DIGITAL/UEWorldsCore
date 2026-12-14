// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Dialogue/UWDialogueTypes.h"
#include "UWDialogueComponent.generated.h"

class UUWDialogueTree;
class UUWDialogueSubsystem;

/**
 * UUWDialogueComponent - Placed on NPCs to give them dialogue capability.
 *
 * Manages which dialogue trees are available on this NPC, selects the best
 * one for the current context, and tracks per-player conversation state
 * (cooldowns, one-shot completion, dialogue flags).
 *
 * Usage:
 * 1. Add this component to an NPC actor.
 * 2. Assign DialogueTrees in the editor.
 * 3. Call StartDialogue(PlayerActor) when the player interacts.
 * 4. The subsystem manages the conversation flow; listen to delegates for UI.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWSOCIAL_API UUWDialogueComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWDialogueComponent();

	// ========== Configuration ==========

	/** Dialogue trees available on this NPC, ordered by priority (highest first).
	 *  The component selects the first tree whose AvailabilityConditions pass. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Config")
	TArray<TObjectPtr<UUWDialogueTree>> DialogueTrees;

	/** Maximum conversation range (world units). 0 = no range check. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Config", meta = (ClampMin = "0.0"))
	float MaxConversationRange = 500.0f;

	/** If true, the NPC turns to face the player while the conversation runs, and keeps
	 *  tracking them if they walk around. Yaw only - an NPC that pitched toward a player
	 *  standing on a table would lie down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Config")
	bool bFacePlayerDuringDialogue = true;

	/** Turn rate while facing a conversation partner (degrees per second).
	 *  0 = snap instantly, which is also what a component with no tick budget gets. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Config",
		meta = (EditCondition = "bFacePlayerDuringDialogue", ClampMin = "0.0"))
	float FacingTurnRate = 360.0f;

	/** Default speaker name for this NPC (used when node doesn't override) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Config")
	FText NPCDisplayName;

	// ========== Dialogue Flow ==========

	/** Start a dialogue with a player. Selects the best tree and begins conversation.
	 *  @return true if dialogue started successfully. */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue")
	bool StartDialogue(AActor* PlayerActor);

	/** Start a dialogue with a specific tree, which the NPC need not carry in DialogueTrees
	 *  at all - this is how a scripted moment overrides the NPC's own priorities.
	 *  Selection is bypassed; range, "already talking", and the given tree's own one-shot
	 *  and cooldown record are not.
	 *  @return true if dialogue started successfully. */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue")
	bool StartDialogueWithTree(AActor* PlayerActor, UUWDialogueTree* Tree);

	/** Advance to a specific node in the current conversation.
	 *  Called internally by the subsystem when a response is selected. */
	void AdvanceToNode(AActor* PlayerActor, FName NodeID);

	/** Select a response in the current dialogue.
	 *  @param ResponseIndex Index into the current node's Responses array.
	 *  @return true if response was valid and dialogue advanced. */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue")
	bool SelectResponse(AActor* PlayerActor, int32 ResponseIndex);

	/** End the current dialogue with a player (graceful exit). */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue")
	void EndDialogue(AActor* PlayerActor);

	// ========== State Queries ==========

	/** Is this NPC currently in a conversation with anyone? */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	bool IsInConversation() const;

	/** Is this NPC in a conversation with a specific player? */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	bool IsInConversationWith(AActor* PlayerActor) const;

	/** Can this NPC start a dialogue with the given player right now, choosing its own
	 *  tree? False when nobody is free, the player is out of range, or the NPC has no
	 *  available tree of its own. */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	bool CanStartDialogue(AActor* PlayerActor) const;

	/** Everything CanStartDialogue checks except which tree: both are free, in range and
	 *  not already talking to each other. This is the part a forced tree still obeys. */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	bool CanTalkTo(AActor* PlayerActor) const;

	/** Get the currently active dialogue tree for a player (null if not in conversation) */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	UUWDialogueTree* GetActiveTree(AActor* PlayerActor) const;

	/** Get the current node ID for a player (NAME_None if not in conversation) */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	FName GetCurrentNodeID(AActor* PlayerActor) const;

	/** Get available responses for the current node, filtered by conditions.
	 *  Returns only responses whose conditions pass. */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue|State")
	TArray<FUWDialogueResponse> GetAvailableResponses(AActor* PlayerActor) const;

	/** Get the current dialogue node for a player (null if not in conversation) */
	const FUWDialogueNode* GetCurrentNode(AActor* PlayerActor) const;

	/** Blueprint-friendly current node lookup. Returns true if in conversation. */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	bool GetCurrentDialogueNode(AActor* PlayerActor, FUWDialogueNode& OutNode) const;

	/** Select the best dialogue tree for the given player context.
	 *  Evaluates availability conditions and priority. */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue")
	UUWDialogueTree* SelectBestTree(AActor* PlayerActor) const;

	/** Who this NPC is currently turning toward, if anyone. Null when facing is off,
	 *  when nobody is talking, or when the partner has been destroyed. */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|State")
	AActor* GetFacingTarget() const { return FacingTarget.Get(); }

	// ========== Dialogue Flags ==========

	/** Get persistent dialogue flags for a player (survives conversation boundaries) */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|Flags")
	bool HasDialogueFlag(AActor* PlayerActor, FName FlagName) const;

	/** Set a persistent dialogue flag for a player */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue|Flags")
	void SetDialogueFlag(AActor* PlayerActor, FName FlagName);

	/** Clear a persistent dialogue flag for a player */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue|Flags")
	void ClearDialogueFlag(AActor* PlayerActor, FName FlagName);

	/** Get all dialogue flags for a player */
	const TSet<FName>& GetDialogueFlags(AActor* PlayerActor) const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Dialogue|Events")
	FUWOnDialogueStarted OnDialogueStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW Dialogue|Events")
	FUWOnDialogueNodeEntered OnDialogueNodeEntered;

	UPROPERTY(BlueprintAssignable, Category = "UW Dialogue|Events")
	FUWOnDialogueResponseSelected OnDialogueResponseSelected;

	UPROPERTY(BlueprintAssignable, Category = "UW Dialogue|Events")
	FUWOnDialogueEnded OnDialogueEnded;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when dialogue starts */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Dialogue|Events", meta = (DisplayName = "On Dialogue Started"))
	void K2_OnDialogueStarted(AActor* PlayerActor, UUWDialogueTree* Tree);

	/** Blueprint event when dialogue ends */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Dialogue|Events", meta = (DisplayName = "On Dialogue Ended"))
	void K2_OnDialogueEnded(AActor* PlayerActor);

	/** Blueprint event when node is entered */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Dialogue|Events", meta = (DisplayName = "On Node Entered"))
	void K2_OnNodeEntered(AActor* PlayerActor, FName NodeID);

private:
	/** Per-player persistent dialogue flags (survive across conversations).
	 *  Key: Player unique ID string -> Set of flag names. */
	TMap<FString, TSet<FName>> PersistentFlags;

	/** Per-player conversation cooldowns (dialogue tree ID -> world time when available again) */
	TMap<FString, TMap<FName, double>> TreeCooldowns;

	/** Per-player one-shot tracking (dialogue tree IDs already played) */
	TMap<FString, TSet<FName>> CompletedOneShotTrees;

	/** Active conversations keyed by player unique ID string */
	TMap<FString, FUWActiveConversation> ActiveConversations;

	/** Empty flag set for safe const ref returns */
	static const TSet<FName> EmptyFlagSet;

	/** Get a stable player key for map lookups */
	static FString GetPlayerKey(AActor* PlayerActor);

	/** Check if a tree is available (not on cooldown, not one-shot completed) */
	bool IsTreeAvailable(AActor* PlayerActor, const UUWDialogueTree* Tree) const;

	/** Record that a tree was completed (for one-shot and cooldowns) */
	void RecordTreeCompletion(AActor* PlayerActor, const UUWDialogueTree* Tree);

	/** Get the dialogue subsystem */
	UUWDialogueSubsystem* GetDialogueSubsystem() const;

	// ========== Facing ==========

	/** Start turning the owner toward this player. No-op when facing is disabled. */
	void BeginFacing(AActor* PlayerActor);

	/** Stop turning toward this player. If another conversation is still running - two
	 *  players at one innkeeper is legal - the NPC turns to whoever is left instead of
	 *  freezing mid-turn. */
	void StopFacing(AActor* PlayerActor);

	/** Apply one step of the turn. DeltaTime 0 moves nothing unless FacingTurnRate is 0,
	 *  which is what makes "snap" and "start of the first frame" the same thing. */
	void UpdateFacing(float DeltaTime);

	/** The yaw the owner needs to look at FacingTarget. False when there is no direction
	 *  to face: no target, no owner, or both standing in the same spot. */
	bool GetDesiredFacingYaw(float& OutYaw) const;

	/** The conversation partner being tracked. Weak: a player can be destroyed mid-sentence. */
	TWeakObjectPtr<AActor> FacingTarget;
};
