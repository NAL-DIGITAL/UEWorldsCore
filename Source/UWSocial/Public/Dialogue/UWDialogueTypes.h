// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWDialogueTypes.generated.h"

class UUWItem;
class UUWQuest;
class UUWDialogueTree;

// ============================================================================
// Enums
// ============================================================================

/** Who is speaking in this dialogue node */
UENUM(BlueprintType)
enum class EUWDialogueSpeaker : uint8
{
	/** An NPC is speaking */
	NPC        UMETA(DisplayName = "NPC"),
	/** The player character is speaking */
	Player     UMETA(DisplayName = "Player"),
	/** System/narrator text */
	Narrator   UMETA(DisplayName = "Narrator")
};

/** Type of condition to evaluate for dialogue availability */
UENUM(BlueprintType)
enum class EUWDialogueConditionType : uint8
{
	/** No condition (always true) */
	None               UMETA(DisplayName = "None"),
	/** Check if player has specific gameplay tags */
	HasGameplayTag     UMETA(DisplayName = "Has Gameplay Tag"),
	/** Check if a quest is in a specific state */
	QuestState         UMETA(DisplayName = "Quest State"),
	/** Check if player has a specific item */
	HasItem            UMETA(DisplayName = "Has Item"),
	/** Check NPC opinion axis (trust, respect, etc.) above threshold */
	OpinionAbove       UMETA(DisplayName = "Opinion Above Threshold"),
	/** Check NPC opinion axis below threshold */
	OpinionBelow       UMETA(DisplayName = "Opinion Below Threshold"),
	/** Check if a dialogue flag is set (local state) */
	DialogueFlag       UMETA(DisplayName = "Dialogue Flag Set"),
	/** Check if a custom gameplay tag is present on the NPC actor */
	NPCHasTag          UMETA(DisplayName = "NPC Has Tag")
};

/** What opinion axis to check in opinion conditions */
UENUM(BlueprintType)
enum class EUWOpinionAxis : uint8
{
	Trust      UMETA(DisplayName = "Trust"),
	Respect    UMETA(DisplayName = "Respect"),
	Fear       UMETA(DisplayName = "Fear"),
	Affection  UMETA(DisplayName = "Affection"),
	Rivalry    UMETA(DisplayName = "Rivalry")
};

/** Type of effect to execute when entering a node or selecting a response */
UENUM(BlueprintType)
enum class EUWDialogueEffectType : uint8
{
	/** No effect */
	None              UMETA(DisplayName = "None"),
	/** Start a quest */
	StartQuest        UMETA(DisplayName = "Start Quest"),
	/** Complete a quest */
	CompleteQuest     UMETA(DisplayName = "Complete Quest"),
	/** Grant an item to the player */
	GrantItem         UMETA(DisplayName = "Grant Item"),
	/** Remove an item from the player */
	RemoveItem        UMETA(DisplayName = "Remove Item"),
	/** Modify NPC opinion toward this player */
	ModifyOpinion     UMETA(DisplayName = "Modify Opinion"),
	/** Add a gameplay tag to the player */
	GrantTag          UMETA(DisplayName = "Grant Tag"),
	/** Remove a gameplay tag from the player */
	RemoveTag         UMETA(DisplayName = "Remove Tag"),
	/** Set a dialogue flag (persisted per-player) */
	SetDialogueFlag   UMETA(DisplayName = "Set Dialogue Flag"),
	/** Clear a dialogue flag */
	ClearDialogueFlag UMETA(DisplayName = "Clear Dialogue Flag"),
	/** Broadcast a signal to connected primitives */
	BroadcastSignal   UMETA(DisplayName = "Broadcast Signal"),
	/** Apply an opinion event tag on the NPC's opinion component */
	ApplyOpinionEvent UMETA(DisplayName = "Apply Opinion Event")
};

// ============================================================================
// Condition Struct
// ============================================================================

/**
 * FUWDialogueCondition - A single condition that gates dialogue node/response availability.
 * Each condition is evaluated at runtime against the player and NPC state.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWDialogueCondition
{
	GENERATED_BODY()

	/** Type of condition to evaluate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition")
	EUWDialogueConditionType ConditionType = EUWDialogueConditionType::None;

	/** If true, invert the condition result (NOT) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition")
	bool bInvert = false;

	// ----- Tag conditions -----

	/** Tag to check (for HasGameplayTag, NPCHasTag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition",
		meta = (EditCondition = "ConditionType == EUWDialogueConditionType::HasGameplayTag || ConditionType == EUWDialogueConditionType::NPCHasTag"))
	FGameplayTag RequiredTag;

	// ----- Quest conditions -----

	/** Quest asset to check (for QuestState) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition",
		meta = (EditCondition = "ConditionType == EUWDialogueConditionType::QuestState"))
	TSoftObjectPtr<UUWQuest> QuestAsset;

	/** Required quest state (for QuestState) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition",
		meta = (EditCondition = "ConditionType == EUWDialogueConditionType::QuestState"))
	FName RequiredQuestState = NAME_None;

	// ----- Item conditions -----

	/** Item to check (for HasItem) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition",
		meta = (EditCondition = "ConditionType == EUWDialogueConditionType::HasItem"))
	TSoftObjectPtr<UUWItem> ItemAsset;

	/** Minimum item count (for HasItem) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition",
		meta = (EditCondition = "ConditionType == EUWDialogueConditionType::HasItem", ClampMin = "1"))
	int32 RequiredItemCount = 1;

	// ----- Opinion conditions -----

	/** Which opinion axis to check (for OpinionAbove/Below) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition",
		meta = (EditCondition = "ConditionType == EUWDialogueConditionType::OpinionAbove || ConditionType == EUWDialogueConditionType::OpinionBelow"))
	EUWOpinionAxis OpinionAxis = EUWOpinionAxis::Trust;

	/** Threshold value (0-1) for opinion checks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition",
		meta = (EditCondition = "ConditionType == EUWDialogueConditionType::OpinionAbove || ConditionType == EUWDialogueConditionType::OpinionBelow",
		ClampMin = "0.0", ClampMax = "1.0"))
	float OpinionThreshold = 0.5f;

	// ----- Dialogue flag conditions -----

	/** Flag name to check (for DialogueFlag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Condition",
		meta = (EditCondition = "ConditionType == EUWDialogueConditionType::DialogueFlag"))
	FName DialogueFlagName;
};

// ============================================================================
// Effect Struct
// ============================================================================

/**
 * FUWDialogueEffect - A single effect to execute during dialogue.
 * Effects are fired when entering a node (OnEnter) or selecting a response.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWDialogueEffect
{
	GENERATED_BODY()

	/** Type of effect to execute */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect")
	EUWDialogueEffectType EffectType = EUWDialogueEffectType::None;

	// ----- Quest effects -----

	/** Quest asset (for StartQuest, CompleteQuest) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::StartQuest || EffectType == EUWDialogueEffectType::CompleteQuest"))
	TSoftObjectPtr<UUWQuest> QuestAsset;

	// ----- Item effects -----

	/** Item asset (for GrantItem, RemoveItem) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::GrantItem || EffectType == EUWDialogueEffectType::RemoveItem"))
	TSoftObjectPtr<UUWItem> ItemAsset;

	/** Item count (for GrantItem, RemoveItem) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::GrantItem || EffectType == EUWDialogueEffectType::RemoveItem",
		ClampMin = "1"))
	int32 ItemCount = 1;

	// ----- Opinion effects -----

	/** Which opinion axis to modify (for ModifyOpinion) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::ModifyOpinion"))
	EUWOpinionAxis OpinionAxis = EUWOpinionAxis::Trust;

	/** Delta to apply (for ModifyOpinion, -1 to +1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::ModifyOpinion",
		ClampMin = "-1.0", ClampMax = "1.0"))
	float OpinionDelta = 0.0f;

	/** Opinion event tag to apply (for ApplyOpinionEvent) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::ApplyOpinionEvent"))
	FGameplayTag OpinionEventTag;

	// ----- Tag effects -----

	/** Tag to grant or remove (for GrantTag, RemoveTag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::GrantTag || EffectType == EUWDialogueEffectType::RemoveTag"))
	FGameplayTag TargetTag;

	// ----- Dialogue flag effects -----

	/** Flag name (for SetDialogueFlag, ClearDialogueFlag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::SetDialogueFlag || EffectType == EUWDialogueEffectType::ClearDialogueFlag"))
	FName DialogueFlagName;

	// ----- Signal effects -----

	/** Signal name (for BroadcastSignal) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::BroadcastSignal"))
	FName SignalName;

	/** Signal float value (for BroadcastSignal) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Effect",
		meta = (EditCondition = "EffectType == EUWDialogueEffectType::BroadcastSignal"))
	float SignalValue = 0.0f;
};

// ============================================================================
// Response Struct
// ============================================================================

/**
 * FUWDialogueResponse - A player-selectable response/choice within a dialogue node.
 * Each response can have conditions (visibility) and effects (executed on selection).
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWDialogueResponse
{
	GENERATED_BODY()

	/** Text displayed to the player as a choice */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Response")
	FText ResponseText;

	/** Node to navigate to after selecting this response (NAME_None = end dialogue) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Response")
	FName TargetNodeID;

	/** Conditions that must be met for this response to appear.
	 *  All conditions must pass (AND logic). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Response")
	TArray<FUWDialogueCondition> Conditions;

	/** Effects executed immediately when this response is selected */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Response")
	TArray<FUWDialogueEffect> Effects;

	/** Optional preview text shown in tooltip/hover (e.g. "[Lie]", "[Intimidate]") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Response")
	FText PreviewTag;

	/** Priority for ordering (higher = shown first). Ties use array order. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Response")
	int32 SortPriority = 0;
};

// ============================================================================
// Node Struct
// ============================================================================

/**
 * FUWDialogueNode - A single node in a dialogue tree.
 * Represents one "beat" of conversation: who is speaking, what they say,
 * what the player can respond with, and what effects trigger.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWDialogueNode
{
	GENERATED_BODY()

	/** Unique node ID within this dialogue tree */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node")
	FName NodeID;

	/** Who is speaking in this node */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node")
	EUWDialogueSpeaker Speaker = EUWDialogueSpeaker::NPC;

	/** Speaker name override (if empty, uses NPC/Player display name) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node")
	FText SpeakerNameOverride;

	/** The dialogue text spoken by the speaker */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node", meta = (MultiLine = true))
	FText DialogueText;

	/** Conditions required for this node to be reachable.
	 *  Evaluated when determining which start node to use (for EntryNodes). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node")
	TArray<FUWDialogueCondition> EntryConditions;

	/** Effects executed when this node is entered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node")
	TArray<FUWDialogueEffect> OnEnterEffects;

	/** Effects executed when this node is exited */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node")
	TArray<FUWDialogueEffect> OnExitEffects;

	/** Player responses (choices). If empty, this is a pass-through node. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node")
	TArray<FUWDialogueResponse> Responses;

	/** If no responses, auto-advance to this node (NAME_None = end dialogue).
	 *  Used for NPC monologue sequences. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node",
		meta = (EditCondition = "Responses.Num() == 0"))
	FName NextNodeID;

	/** Auto-advance delay in seconds (for pass-through nodes). 0 = wait for input. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node",
		meta = (ClampMin = "0.0"))
	float AutoAdvanceDelay = 0.0f;

	/** Optional animation/gesture tag to play on the speaker when this node is entered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node")
	FGameplayTag GestureTag;

	/** Optional sound cue to play on the speaker */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Dialogue|Node")
	TSoftObjectPtr<USoundBase> VoiceLine;
};

// ============================================================================
// Active Conversation State
// ============================================================================

/**
 * FUWActiveConversation - Runtime state tracking for an in-progress conversation.
 * Managed by UUWDialogueSubsystem, one per active player-NPC pair.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWActiveConversation
{
	GENERATED_BODY()

	/** Unique conversation ID */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	FGuid ConversationID;

	/** The dialogue tree being played */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	TObjectPtr<UUWDialogueTree> DialogueTree;

	/** The NPC actor participating in this conversation */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	TWeakObjectPtr<AActor> NPCActor;

	/** The player actor participating in this conversation */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	TWeakObjectPtr<AActor> PlayerActor;

	/** Current node ID */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	FName CurrentNodeID;

	/** World time when conversation started */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	double StartTime = 0.0;

	/** Dialogue flags set during this conversation (per-conversation scope) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	TSet<FName> ConversationFlags;

	bool IsValid() const { return DialogueTree != nullptr && NPCActor.IsValid() && PlayerActor.IsValid(); }
};

/**
 * FUWDialogueHistoryEntry - Record of a past conversation, stored by the subsystem.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWDialogueHistoryEntry
{
	GENERATED_BODY()

	/** Which dialogue tree was used */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	TSoftObjectPtr<UUWDialogueTree> DialogueTree;

	/** NPC class that participated */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	TSoftClassPtr<AActor> NPCClass;

	/** World time when conversation ended */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	double EndTime = 0.0;

	/** Which node the conversation ended on (to track branches taken) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	FName FinalNodeID;

	/** Flags that were set during the conversation */
	UPROPERTY(BlueprintReadOnly, Category = "UW Dialogue")
	TSet<FName> FlagsSet;
};

// ============================================================================
// Delegates
// ============================================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FUWOnDialogueStarted, AActor*, NPCActor, AActor*, PlayerActor, UUWDialogueTree*, DialogueTree);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
	FUWOnDialogueNodeEntered, AActor*, NPCActor, AActor*, PlayerActor, UUWDialogueTree*, DialogueTree, FName, NodeID);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
	FUWOnDialogueResponseSelected, AActor*, NPCActor, AActor*, PlayerActor, FName, NodeID, int32, ResponseIndex);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FUWOnDialogueEnded, AActor*, NPCActor, AActor*, PlayerActor);
