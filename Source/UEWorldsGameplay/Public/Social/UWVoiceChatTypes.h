// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWSocialTypes.h"
#include "UWVoiceChatTypes.generated.h"

// Voice chat mode
UENUM(BlueprintType)
enum class EUWVoiceMode : uint8
{
	PushToTalk,
	VoiceActivated,
	AlwaysOn,
	Muted
};

// Voice channel type
UENUM(BlueprintType)
enum class EUWVoiceChannel : uint8
{
	Proximity,    // Distance-based falloff
	World,        // Everyone in world
	Party,        // Party members only
	Team,         // Team members only
	Private       // Direct call
};

// Speaker state
UENUM(BlueprintType)
enum class EUWSpeakerState : uint8
{
	Silent,
	Speaking,
	Muted,
	Deafened
};

// Voice chat participant
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWVoiceParticipant
{
	GENERATED_BODY()

	// Player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FString PlayerID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FString DisplayName;

	// Current state
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	EUWSpeakerState State = EUWSpeakerState::Silent;

	// Voice volume (0-1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float Volume = 1.0f;

	// Current speaking volume level (for UI indicator)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float SpeakingLevel = 0.0f;

	// Distance from local player (for proximity)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float Distance = 0.0f;

	// Is locally muted by player
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	bool bLocallyMuted = false;

	// Is globally muted (server/moderation)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	bool bGloballyMuted = false;

	// World position for spatialization
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FVector Position;
};

// Voice zone - area with special voice settings
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWVoiceZone
{
	GENERATED_BODY()

	// Zone ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FString ZoneID;

	// Zone name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FString ZoneName;

	// Voice channel override
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	EUWVoiceChannel ChannelOverride = EUWVoiceChannel::Proximity;

	// Custom range override (0 = use default)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float RangeOverride = 0.0f;

	// Isolate voice within zone
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	bool bIsolated = false;

	// Echo/reverb settings
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float ReverbAmount = 0.0f;
};

// Voice chat settings
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWVoiceSettings
{
	GENERATED_BODY()

	// Voice mode
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	EUWVoiceMode VoiceMode = EUWVoiceMode::PushToTalk;

	// Input device name (empty = default)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FString InputDevice;

	// Output device name (empty = default)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FString OutputDevice;

	// Microphone volume (0-2, 1 = normal)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float MicrophoneVolume = 1.0f;

	// Master voice volume (0-1)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float MasterVolume = 1.0f;

	// Voice activation threshold (for voice activated mode)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float ActivationThreshold = 0.02f;

	// Proximity range (in cm, max distance to hear)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float ProximityRange = 2000.0f;

	// Proximity falloff start (in cm, distance at which falloff begins)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	float ProximityFalloffStart = 500.0f;

	// Enable 3D spatialization
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	bool bEnable3DAudio = true;

	// Enable noise suppression
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	bool bNoiseSuppression = true;

	// Enable echo cancellation
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	bool bEchoCancellation = true;

	// Enable automatic gain control
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	bool bAutomaticGainControl = true;

	// Who can hear you
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	EUWPrivacySetting WhoCanHear = EUWPrivacySetting::Everyone;

	// Push to talk key
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FKey PushToTalkKey;

	// Mute key
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FKey MuteKey;

	// Deafen key
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FKey DeafenKey;
};

// Private call
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPrivateCall
{
	GENERATED_BODY()

	// Call ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FString CallID;

	// Other participant
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FUWPlayerProfile OtherParticipant;

	// Is incoming call
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	bool bIsIncoming = false;

	// Call start time
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	FDateTime StartTime;

	// Is call active
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voice")
	bool bIsActive = false;

	FUWPrivateCall() : StartTime(FDateTime::Now()) {}
};
