// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWVoiceChatTypes.h"
#include "UWVoiceChatSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVoiceParticipantJoined, const FUWVoiceParticipant&, Participant);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnVoiceParticipantLeft, const FString&, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnVoiceParticipantSpeaking, const FString&, PlayerID, float, Level);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnVoiceParticipantStateChanged, const FString&, PlayerID, EUWSpeakerState, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnIncomingCall, const FUWPrivateCall&, Call);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnCallEnded, const FString&, CallID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLocalSpeakingChanged, bool, bIsSpeaking);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnteredVoiceZone, const FUWVoiceZone&, Zone);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLeftVoiceZone);

/**
 * Voice chat subsystem - manages proximity and channel-based voice chat
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWVoiceChatSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Connection ---

	// Connect to voice server
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool ConnectVoice();

	// Disconnect from voice server
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void DisconnectVoice();

	// Is connected to voice
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool IsVoiceConnected() const { return bIsConnected; }

	// --- Channels ---

	// Join voice channel
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool JoinChannel(EUWVoiceChannel Channel);

	// Leave voice channel
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool LeaveChannel(EUWVoiceChannel Channel);

	// Get current channel
	UFUNCTION(BlueprintCallable, Category = "Voice")
	EUWVoiceChannel GetCurrentChannel() const { return CurrentChannel; }

	// Is in channel
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool IsInChannel(EUWVoiceChannel Channel) const;

	// --- Speaking ---

	// Start speaking (push to talk)
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void StartSpeaking();

	// Stop speaking (push to talk)
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void StopSpeaking();

	// Is currently speaking
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool IsSpeaking() const { return bIsSpeaking; }

	// Get current microphone level
	UFUNCTION(BlueprintCallable, Category = "Voice")
	float GetMicrophoneLevel() const { return CurrentMicLevel; }

	// --- Muting ---

	// Mute self
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void MuteSelf();

	// Unmute self
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void UnmuteSelf();

	// Is self muted
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool IsSelfMuted() const { return bIsSelfMuted; }

	// Deafen (mute all incoming)
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void Deafen();

	// Undeafen
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void Undeafen();

	// Is deafened
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool IsDeafened() const { return bIsDeafened; }

	// Mute specific player locally
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void MutePlayer(const FString& PlayerID);

	// Unmute specific player locally
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void UnmutePlayer(const FString& PlayerID);

	// Is player locally muted
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool IsPlayerMuted(const FString& PlayerID) const;

	// Set player volume
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void SetPlayerVolume(const FString& PlayerID, float Volume);

	// Get player volume
	UFUNCTION(BlueprintCallable, Category = "Voice")
	float GetPlayerVolume(const FString& PlayerID) const;

	// --- Participants ---

	// Get all voice participants
	UFUNCTION(BlueprintCallable, Category = "Voice")
	TArray<FUWVoiceParticipant> GetParticipants() const;

	// Get participants in range
	UFUNCTION(BlueprintCallable, Category = "Voice")
	TArray<FUWVoiceParticipant> GetParticipantsInRange() const;

	// Get speaking participants
	UFUNCTION(BlueprintCallable, Category = "Voice")
	TArray<FUWVoiceParticipant> GetSpeakingParticipants() const;

	// Get participant by ID
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool GetParticipant(const FString& PlayerID, FUWVoiceParticipant& OutParticipant) const;

	// --- Private Calls ---

	// Start private call with player
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool StartCall(const FString& PlayerID);

	// Accept incoming call
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool AcceptCall(const FString& CallID);

	// Decline incoming call
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool DeclineCall(const FString& CallID);

	// End current call
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool EndCall();

	// Is in call
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool IsInCall() const { return CurrentCall.bIsActive; }

	// Get current call
	UFUNCTION(BlueprintCallable, Category = "Voice")
	FUWPrivateCall GetCurrentCall() const { return CurrentCall; }

	// Get incoming calls
	UFUNCTION(BlueprintCallable, Category = "Voice")
	TArray<FUWPrivateCall> GetIncomingCalls() const { return IncomingCalls; }

	// --- Settings ---

	// Get voice settings
	UFUNCTION(BlueprintCallable, Category = "Voice")
	FUWVoiceSettings GetVoiceSettings() const { return VoiceSettings; }

	// Set voice settings
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void SetVoiceSettings(const FUWVoiceSettings& Settings);

	// Set voice mode
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void SetVoiceMode(EUWVoiceMode Mode);

	// Set microphone volume
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void SetMicrophoneVolume(float Volume);

	// Set master volume
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void SetMasterVolume(float Volume);

	// Get available input devices
	UFUNCTION(BlueprintCallable, Category = "Voice")
	TArray<FString> GetAvailableInputDevices() const;

	// Get available output devices
	UFUNCTION(BlueprintCallable, Category = "Voice")
	TArray<FString> GetAvailableOutputDevices() const;

	// Set input device
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void SetInputDevice(const FString& DeviceName);

	// Set output device
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void SetOutputDevice(const FString& DeviceName);

	// --- Voice Zones ---

	// Enter voice zone
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void EnterVoiceZone(const FUWVoiceZone& Zone);

	// Exit voice zone
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void ExitVoiceZone();

	// Get current voice zone
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool GetCurrentVoiceZone(FUWVoiceZone& OutZone) const;

	// Is in voice zone
	UFUNCTION(BlueprintCallable, Category = "Voice")
	bool IsInVoiceZone() const { return bInVoiceZone; }

	// --- Proximity Update ---

	// Update local player position (call every frame for proximity voice)
	UFUNCTION(BlueprintCallable, Category = "Voice")
	void UpdateLocalPosition(FVector Position, FRotator Rotation);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Voice|Events")
	FOnVoiceParticipantJoined OnVoiceParticipantJoined;

	UPROPERTY(BlueprintAssignable, Category = "Voice|Events")
	FOnVoiceParticipantLeft OnVoiceParticipantLeft;

	UPROPERTY(BlueprintAssignable, Category = "Voice|Events")
	FOnVoiceParticipantSpeaking OnVoiceParticipantSpeaking;

	UPROPERTY(BlueprintAssignable, Category = "Voice|Events")
	FOnVoiceParticipantStateChanged OnVoiceParticipantStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Voice|Events")
	FOnIncomingCall OnIncomingCall;

	UPROPERTY(BlueprintAssignable, Category = "Voice|Events")
	FOnCallEnded OnCallEnded;

	UPROPERTY(BlueprintAssignable, Category = "Voice|Events")
	FOnLocalSpeakingChanged OnLocalSpeakingChanged;

	UPROPERTY(BlueprintAssignable, Category = "Voice|Events")
	FOnEnteredVoiceZone OnEnteredVoiceZone;

	UPROPERTY(BlueprintAssignable, Category = "Voice|Events")
	FOnLeftVoiceZone OnLeftVoiceZone;

protected:
	// Voice settings
	UPROPERTY()
	FUWVoiceSettings VoiceSettings;

	// Current channel
	UPROPERTY()
	EUWVoiceChannel CurrentChannel = EUWVoiceChannel::Proximity;

	// Joined channels
	UPROPERTY()
	TSet<EUWVoiceChannel> JoinedChannels;

	// Voice participants
	UPROPERTY()
	TMap<FString, FUWVoiceParticipant> Participants;

	// Locally muted players
	UPROPERTY()
	TSet<FString> MutedPlayers;

	// Player volume overrides
	UPROPERTY()
	TMap<FString, float> PlayerVolumes;

	// Current private call
	UPROPERTY()
	FUWPrivateCall CurrentCall;

	// Incoming calls
	UPROPERTY()
	TArray<FUWPrivateCall> IncomingCalls;

	// Current voice zone
	UPROPERTY()
	FUWVoiceZone CurrentVoiceZone;

	// State
	bool bIsConnected = false;
	bool bIsSpeaking = false;
	bool bIsSelfMuted = false;
	bool bIsDeafened = false;
	bool bInVoiceZone = false;
	float CurrentMicLevel = 0.0f;

	// Local player position
	FVector LocalPosition;
	FRotator LocalRotation;

	// Calculate volume for participant based on distance
	float CalculateProximityVolume(float Distance) const;

	// Update participant volumes based on proximity
	void UpdateProximityVolumes();

	// Handle incoming participant data
	void HandleParticipantUpdate(const FUWVoiceParticipant& Participant);

	// Handle participant left
	void HandleParticipantLeft(const FString& PlayerID);

	// Handle incoming call
	void HandleIncomingCall(const FUWPrivateCall& Call);

	// Timer for proximity updates
	FTimerHandle ProximityUpdateTimer;
};
