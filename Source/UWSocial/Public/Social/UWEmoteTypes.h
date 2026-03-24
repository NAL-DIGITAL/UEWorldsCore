// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWEmoteTypes.generated.h"

/** Category of emote */
UENUM(BlueprintType)
enum class EUWEmoteCategory : uint8
{
	Greeting   UMETA(DisplayName = "Greeting"),
	Dance      UMETA(DisplayName = "Dance"),
	Taunt      UMETA(DisplayName = "Taunt"),
	Reaction   UMETA(DisplayName = "Reaction"),
	Gesture    UMETA(DisplayName = "Gesture"),
	Custom     UMETA(DisplayName = "Custom")
};

/** How an emote is triggered */
UENUM(BlueprintType)
enum class EUWEmoteTrigger : uint8
{
	Instant    UMETA(DisplayName = "Instant"),
	Looping    UMETA(DisplayName = "Looping"),
	Toggle     UMETA(DisplayName = "Toggle")
};

/** Interaction type — solo, paired, group, or context-dependent */
UENUM(BlueprintType)
enum class EUWEmoteInteraction : uint8
{
	Solo        UMETA(DisplayName = "Solo"),
	Paired      UMETA(DisplayName = "Paired"),
	Group       UMETA(DisplayName = "Group"),
	Contextual  UMETA(DisplayName = "Contextual")
};

/**
 * Definition of a single emote that can be played.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWEmoteDefinition
{
	GENERATED_BODY()

	/** Unique emote ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	FName EmoteID;

	/** Display name of the emote */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	FText DisplayName;

	/** Category for UI grouping */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	EUWEmoteCategory Category = EUWEmoteCategory::Gesture;

	/** Trigger behavior */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	EUWEmoteTrigger TriggerType = EUWEmoteTrigger::Instant;

	/** Animation montage to play */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	TSoftObjectPtr<UAnimMontage> AnimMontage;

	/** Optional sound to play with the emote */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	TSoftObjectPtr<USoundBase> Sound;

	/** Duration override (0 = use montage length) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote", meta = (ClampMin = "0.0"))
	float Duration = 0.0f;

	/** Cooldown before this emote can be played again */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote", meta = (ClampMin = "0.0"))
	float Cooldown = 1.0f;

	/** Whether this emote can be cancelled by movement */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	bool bCancelOnMove = true;

	/** Whether this emote is available by default or must be unlocked */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	bool bDefaultUnlocked = true;

	/** Tags for filtering and categorization */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	FGameplayTagContainer EmoteTags;

	/** Thumbnail icon for UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emote")
	TSoftObjectPtr<UTexture2D> Icon;

	// ========== Paired / Group Emote Fields ==========

	/** Interaction type: solo, paired, group, or contextual */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emotes|Interaction")
	EUWEmoteInteraction InteractionType = EUWEmoteInteraction::Solo;

	/** Animation montage played by the partner in a paired emote */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emotes|Interaction", meta = (EditCondition = "InteractionType == EUWEmoteInteraction::Paired"))
	TSoftObjectPtr<UAnimMontage> PartnerMontage;

	/** Number of participants required (1 = solo, 2 = paired, N = group) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emotes|Interaction", meta = (ClampMin = "1"))
	int32 RequiredParticipants = 1;

	/** Max distance for partner / participant detection */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emotes|Interaction", meta = (ClampMin = "0.0"))
	float ProximityRadius = 300.0f;

	/** Context tags required for contextual emotes (e.g. UW.Context.DanceFloor) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emotes|Interaction", meta = (EditCondition = "InteractionType == EUWEmoteInteraction::Contextual"))
	FGameplayTagContainer ContextTags;

	/** If true, nearby players auto-join group emotes without explicit accept */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emotes|Interaction")
	bool bAutoJoin = false;

	/** Seconds to wait for participants before starting / cancelling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Emotes|Interaction", meta = (ClampMin = "0.0"))
	float SyncDelay = 3.0f;
};

/**
 * Runtime state of an active emote on an actor.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWEmoteState
{
	GENERATED_BODY()

	/** Which emote is playing */
	UPROPERTY(BlueprintReadOnly, Category = "UW Emote")
	FName ActiveEmoteID;

	/** When the emote started playing */
	UPROPERTY(BlueprintReadOnly, Category = "UW Emote")
	float StartTime = 0.0f;

	/** Whether the emote is currently playing */
	UPROPERTY(BlueprintReadOnly, Category = "UW Emote")
	bool bIsPlaying = false;

	/** Whether the emote is in its looping phase */
	UPROPERTY(BlueprintReadOnly, Category = "UW Emote")
	bool bIsLooping = false;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnEmoteStarted, FName, EmoteID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnEmoteStopped, FName, EmoteID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnEmoteUnlocked, FName, EmoteID);

// ========== Paired / Group Emote Delegates ==========

/** Fired when a paired emote request is received from another player */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnEmoteRequestReceived, AActor*, Requester, FName, EmoteID);

/** Fired when a paired emote starts with a partner */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnPairedEmoteStarted, FName, EmoteID, AActor*, Partner);

/** Fired when a group emote starts with multiple participants */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnGroupEmoteStarted, FName, EmoteID, const TArray<AActor*>&, Participants);
