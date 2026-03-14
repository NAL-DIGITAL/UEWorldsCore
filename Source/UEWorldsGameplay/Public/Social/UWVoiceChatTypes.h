// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWVoiceChatTypes.generated.h"

/** Voice chat channel type */
UENUM(BlueprintType)
enum class EUWVoiceChatChannel : uint8
{
	Proximity  UMETA(DisplayName = "Proximity"),
	Group      UMETA(DisplayName = "Group"),
	Team       UMETA(DisplayName = "Team"),
	World      UMETA(DisplayName = "World"),
	Custom     UMETA(DisplayName = "Custom")
};

/** Push-to-talk mode */
UENUM(BlueprintType)
enum class EUWVoiceActivation : uint8
{
	PushToTalk UMETA(DisplayName = "Push to Talk"),
	OpenMic    UMETA(DisplayName = "Open Mic"),
	Disabled   UMETA(DisplayName = "Disabled")
};

/** State of a voice chat participant */
UENUM(BlueprintType)
enum class EUWVoiceState : uint8
{
	Idle       UMETA(DisplayName = "Idle"),
	Speaking   UMETA(DisplayName = "Speaking"),
	Muted      UMETA(DisplayName = "Muted"),
	Deafened   UMETA(DisplayName = "Deafened")
};

/**
 * Configuration for voice chat.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWVoiceChatConfig
{
	GENERATED_BODY()

	/** Activation mode */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW VoiceChat")
	EUWVoiceActivation ActivationMode = EUWVoiceActivation::PushToTalk;

	/** Input volume multiplier (0.0 - 2.0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW VoiceChat", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float InputVolume = 1.0f;

	/** Output volume multiplier (0.0 - 2.0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW VoiceChat", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float OutputVolume = 1.0f;

	/** Proximity range for spatial voice (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW VoiceChat", meta = (ClampMin = "0.0"))
	float ProximityRange = 5000.0f;

	/** Active channel type */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW VoiceChat")
	EUWVoiceChatChannel ActiveChannel = EUWVoiceChatChannel::Proximity;

	/** Noise gate threshold for open mic (0.0 - 1.0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW VoiceChat", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float NoiseGateThreshold = 0.01f;
};

/**
 * Represents a participant in voice chat.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWVoiceChatParticipant
{
	GENERATED_BODY()

	/** Player ID of the participant */
	UPROPERTY(BlueprintReadOnly, Category = "UW VoiceChat")
	FString PlayerID;

	/** Display name */
	UPROPERTY(BlueprintReadOnly, Category = "UW VoiceChat")
	FString DisplayName;

	/** Current voice state */
	UPROPERTY(BlueprintReadOnly, Category = "UW VoiceChat")
	EUWVoiceState VoiceState = EUWVoiceState::Idle;

	/** Current speaking volume level (0.0 - 1.0) */
	UPROPERTY(BlueprintReadOnly, Category = "UW VoiceChat")
	float SpeakingLevel = 0.0f;

	/** Whether locally muted by the local player */
	UPROPERTY(BlueprintReadOnly, Category = "UW VoiceChat")
	bool bLocallyMuted = false;

	/** Per-player volume override (1.0 = default) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW VoiceChat", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float VolumeOverride = 1.0f;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnVoiceStateChanged, const FString&, PlayerID, EUWVoiceState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnVoiceSpeakingLevelChanged, const FString&, PlayerID, float, Level);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnVoiceChannelChanged, EUWVoiceChatChannel, NewChannel);
