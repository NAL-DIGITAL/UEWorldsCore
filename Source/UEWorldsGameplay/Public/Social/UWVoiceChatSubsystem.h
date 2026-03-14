// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Social/UWVoiceChatTypes.h"
#include "UWVoiceChatSubsystem.generated.h"

/**
 * UWVoiceChatSubsystem - Manages voice chat channels, participant state,
 * muting, and proximity-based spatial voice.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWVoiceChatSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Get subsystem from world context */
	UFUNCTION(BlueprintPure, Category = "UW Social|VoiceChat", meta = (WorldContext = "WorldContextObject"))
	static UUWVoiceChatSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Channel Management ==========

	/** Join a voice channel */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	bool JoinVoiceChannel(EUWVoiceChatChannel Channel);

	/** Leave a voice channel */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	bool LeaveVoiceChannel(EUWVoiceChatChannel Channel);

	/** Switch the active speaking channel */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void SetActiveChannel(EUWVoiceChatChannel Channel);

	/** Get the currently active speaking channel */
	UFUNCTION(BlueprintPure, Category = "UW Social|VoiceChat")
	EUWVoiceChatChannel GetActiveChannel() const;

	/** Check if currently in a voice channel */
	UFUNCTION(BlueprintPure, Category = "UW Social|VoiceChat")
	bool IsInVoiceChannel(EUWVoiceChatChannel Channel) const;

	// ========== Self Controls ==========

	/** Mute/unmute self */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void SetSelfMuted(bool bMuted);

	/** Deafen/undeafen self */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void SetSelfDeafened(bool bDeafened);

	/** Check if self is muted */
	UFUNCTION(BlueprintPure, Category = "UW Social|VoiceChat")
	bool IsSelfMuted() const;

	/** Check if self is deafened */
	UFUNCTION(BlueprintPure, Category = "UW Social|VoiceChat")
	bool IsSelfDeafened() const;

	/** Start push-to-talk transmission */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void StartPushToTalk();

	/** Stop push-to-talk transmission */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void StopPushToTalk();

	// ========== Per-Player Controls ==========

	/** Mute a specific player locally */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void MutePlayer(const FString& PlayerID);

	/** Unmute a specific player locally */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void UnmutePlayer(const FString& PlayerID);

	/** Set volume override for a specific player */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void SetPlayerVolume(const FString& PlayerID, float Volume);

	/** Check if a player is locally muted */
	UFUNCTION(BlueprintPure, Category = "UW Social|VoiceChat")
	bool IsPlayerMuted(const FString& PlayerID) const;

	// ========== Configuration ==========

	/** Get voice chat configuration */
	UFUNCTION(BlueprintPure, Category = "UW Social|VoiceChat")
	FUWVoiceChatConfig GetVoiceConfig() const;

	/** Set voice chat configuration */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void SetVoiceConfig(const FUWVoiceChatConfig& Config);

	/** Set voice activation mode */
	UFUNCTION(BlueprintCallable, Category = "UW Social|VoiceChat")
	void SetActivationMode(EUWVoiceActivation Mode);

	// ========== Queries ==========

	/** Get all participants in the current channel */
	UFUNCTION(BlueprintPure, Category = "UW Social|VoiceChat")
	TArray<FUWVoiceChatParticipant> GetParticipants() const;

	/** Get a specific participant */
	UFUNCTION(BlueprintPure, Category = "UW Social|VoiceChat")
	bool GetParticipant(const FString& PlayerID, FUWVoiceChatParticipant& OutParticipant) const;

	// ========== Events ==========

	/** Fired when a participant's voice state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|VoiceChat|Events")
	FUWOnVoiceStateChanged OnVoiceStateChanged;

	/** Fired when a participant's speaking level changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|VoiceChat|Events")
	FUWOnVoiceSpeakingLevelChanged OnVoiceSpeakingLevelChanged;

	/** Fired when the active channel changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|VoiceChat|Events")
	FUWOnVoiceChannelChanged OnVoiceChannelChanged;

protected:
	/** Current voice configuration */
	FUWVoiceChatConfig VoiceConfig;

	/** Channels currently joined */
	TSet<EUWVoiceChatChannel> JoinedVoiceChannels;

	/** Known participants indexed by player ID */
	TMap<FString, FUWVoiceChatParticipant> Participants;

	/** Whether self is muted */
	bool bSelfMuted = false;

	/** Whether self is deafened */
	bool bSelfDeafened = false;

	/** Whether push-to-talk is currently active */
	bool bPushToTalkActive = false;

	/** Update participant state and fire events */
	void UpdateParticipantState(const FString& PlayerID, EUWVoiceState NewState);
};
