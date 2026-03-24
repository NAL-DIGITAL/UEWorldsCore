// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWTutorialTypes.generated.h"

/**
 * How a hint is displayed to the player.
 */
UENUM(BlueprintType)
enum class EUWHintDisplay : uint8
{
	/** Floating text in world space near the hint actor */
	WorldSpace,
	/** 2D overlay on the player's screen */
	ScreenOverlay,
	/** Directional arrow pointing to a target */
	Arrow,
	/** Highlight/outline on a specific actor */
	Highlight,
	/** Context-sensitive prompt (e.g., "Press E to interact") */
	Contextual
};

/**
 * Condition that must be satisfied for a tutorial step to complete.
 */
UENUM(BlueprintType)
enum class EUWTutorialStepCondition : uint8
{
	/** Player enters a designated zone (UWHintVolume overlap) */
	EnterZone,
	/** Player interacts with a specific actor */
	InteractWith,
	/** Player collects a specific item/pickup */
	CollectItem,
	/** Player reaches a location within a radius */
	ReachLocation,
	/** Wait for a specified duration */
	WaitTime,
	/** Listen for a GameplayMessage on a custom tag channel */
	CustomTag,
	/** Player kills an enemy */
	KillEnemy,
	/** Player activates a GAS ability */
	UseAbility
};

/**
 * State of a tutorial sequence for a given player.
 */
UENUM(BlueprintType)
enum class EUWTutorialState : uint8
{
	/** Tutorial has not been started */
	NotStarted,
	/** Tutorial is currently in progress */
	InProgress,
	/** Tutorial was completed successfully */
	Completed,
	/** Tutorial was skipped by the player */
	Skipped
};

/**
 * Data describing how to display a hint to the player.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWHintData
{
	GENERATED_BODY()

	/** Text displayed to the player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint")
	FText HintText;

	/** How the hint is rendered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint")
	EUWHintDisplay DisplayMode = EUWHintDisplay::ScreenOverlay;

	/** How long the hint is shown in seconds. 0 = until dismissed or player leaves zone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint", meta = (ClampMin = "0.0"))
	float Duration = 0.0f;

	/** World-space offset from the hint actor (for WorldSpace and Arrow modes) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint")
	FVector WorldLocation = FVector::ZeroVector;

	/** Actor to highlight (for Highlight mode) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint")
	TSoftObjectPtr<AActor> HighlightActor;

	/** Optional icon to display alongside the hint text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint")
	TSoftObjectPtr<UTexture2D> Icon;

	/** If true, this hint is only shown once per player and never again after dismissal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Hint")
	bool bShowOnce = false;
};

/**
 * A single step within a tutorial sequence.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWTutorialStep
{
	GENERATED_BODY()

	/** Unique identifier for this step within the sequence */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step")
	FName StepID;

	/** Display title */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step")
	FText Title;

	/** Description text shown to the player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step")
	FText Description;

	/** Hint data for visual guidance during this step */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step")
	FUWHintData Hint;

	/** What the player must do to complete this step */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step")
	EUWTutorialStepCondition Condition = EUWTutorialStepCondition::WaitTime;

	/** Tag channel to listen on (for CustomTag condition) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step", meta = (EditCondition = "Condition == EUWTutorialStepCondition::CustomTag"))
	FGameplayTag ConditionTag;

	/** Target actor (for InteractWith condition) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step", meta = (EditCondition = "Condition == EUWTutorialStepCondition::InteractWith"))
	TSoftObjectPtr<AActor> ConditionTarget;

	/** Target location (for ReachLocation condition) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step", meta = (EditCondition = "Condition == EUWTutorialStepCondition::ReachLocation"))
	FVector ConditionLocation = FVector::ZeroVector;

	/** Radius around ConditionLocation that counts as "reached" */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step", meta = (ClampMin = "1.0", EditCondition = "Condition == EUWTutorialStepCondition::ReachLocation"))
	float ConditionRadius = 200.0f;

	/** Duration in seconds (for WaitTime condition) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step", meta = (ClampMin = "0.0", EditCondition = "Condition == EUWTutorialStepCondition::WaitTime"))
	float WaitDuration = 3.0f;

	/** If true, this step can be skipped without blocking sequence progression */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Step")
	bool bOptional = false;
};

/**
 * A complete tutorial sequence definition — an ordered list of steps.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWTutorialSequenceData
{
	GENERATED_BODY()

	/** Unique identifier for this sequence */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Sequence")
	FName SequenceID;

	/** Display name shown to the player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Sequence")
	FText SequenceName;

	/** Ordered steps in this sequence */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Sequence")
	TArray<FUWTutorialStep> Steps;

	/** If true, the player can replay this tutorial after completing it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Sequence")
	bool bReplayable = false;

	/** Optional signal tag broadcast when the sequence is completed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Tutorial|Sequence")
	FGameplayTag CompletionReward;
};

/**
 * Runtime state for an active tutorial being tracked per-player.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWActiveTutorialState
{
	GENERATED_BODY()

	/** Which sequence is being played */
	UPROPERTY(BlueprintReadOnly, Category = "UW Tutorial|State")
	FName SequenceID;

	/** Index into the sequence's Steps array */
	UPROPERTY(BlueprintReadOnly, Category = "UW Tutorial|State")
	int32 CurrentStepIndex = 0;

	/** World time when this tutorial was started */
	UPROPERTY(BlueprintReadOnly, Category = "UW Tutorial|State")
	float StartTime = 0.0f;

	/** World time when the current step began (used for WaitTime condition) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Tutorial|State")
	float StepStartTime = 0.0f;

	/** Whether this entry is valid / active */
	bool IsValid() const { return !SequenceID.IsNone(); }
};
