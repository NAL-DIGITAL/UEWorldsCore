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

/**
 * Definition of a single emote that can be played.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEmoteDefinition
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
};

/**
 * Runtime state of an active emote on an actor.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEmoteState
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
