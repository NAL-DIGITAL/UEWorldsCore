// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWVoiceChatSubsystem.h"
#include "UEWorldsGameplay.h"
#include "Engine/GameInstance.h"

UUWVoiceChatSubsystem* UUWVoiceChatSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UGameInstance* GI = World->GetGameInstance();
	if (!GI)
	{
		return nullptr;
	}

	return GI->GetSubsystem<UUWVoiceChatSubsystem>();
}

void UUWVoiceChatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWSocial, Log, TEXT("UWVoiceChatSubsystem initialized"));
}

void UUWVoiceChatSubsystem::Deinitialize()
{
	JoinedVoiceChannels.Empty();
	Participants.Empty();
	Super::Deinitialize();
}

// ========================================================================
// Channel Management
// ========================================================================

bool UUWVoiceChatSubsystem::JoinVoiceChannel(EUWVoiceChatChannel Channel)
{
	if (JoinedVoiceChannels.Contains(Channel))
	{
		return true;
	}

	JoinedVoiceChannels.Add(Channel);
	UE_LOG(LogUWSocial, Log, TEXT("Joined voice channel %d"), static_cast<int32>(Channel));
	OnVoiceChannelChanged.Broadcast(Channel);

	return true;
}

bool UUWVoiceChatSubsystem::LeaveVoiceChannel(EUWVoiceChatChannel Channel)
{
	if (!JoinedVoiceChannels.Contains(Channel))
	{
		return false;
	}

	JoinedVoiceChannels.Remove(Channel);
	UE_LOG(LogUWSocial, Log, TEXT("Left voice channel %d"), static_cast<int32>(Channel));

	// If we left the active channel, switch to the first remaining or proximity
	if (VoiceConfig.ActiveChannel == Channel)
	{
		if (JoinedVoiceChannels.Num() > 0)
		{
			VoiceConfig.ActiveChannel = *JoinedVoiceChannels.begin();
		}
		else
		{
			VoiceConfig.ActiveChannel = EUWVoiceChatChannel::Proximity;
		}
		OnVoiceChannelChanged.Broadcast(VoiceConfig.ActiveChannel);
	}

	return true;
}

void UUWVoiceChatSubsystem::SetActiveChannel(EUWVoiceChatChannel Channel)
{
	if (VoiceConfig.ActiveChannel == Channel)
	{
		return;
	}

	VoiceConfig.ActiveChannel = Channel;

	// Auto-join if not already joined
	if (!JoinedVoiceChannels.Contains(Channel))
	{
		JoinedVoiceChannels.Add(Channel);
	}

	OnVoiceChannelChanged.Broadcast(Channel);
}

EUWVoiceChatChannel UUWVoiceChatSubsystem::GetActiveChannel() const
{
	return VoiceConfig.ActiveChannel;
}

bool UUWVoiceChatSubsystem::IsInVoiceChannel(EUWVoiceChatChannel Channel) const
{
	return JoinedVoiceChannels.Contains(Channel);
}

// ========================================================================
// Self Controls
// ========================================================================

void UUWVoiceChatSubsystem::SetSelfMuted(bool bMuted)
{
	bSelfMuted = bMuted;
	UE_LOG(LogUWSocial, Log, TEXT("Self mute set to %s"), bMuted ? TEXT("true") : TEXT("false"));
}

void UUWVoiceChatSubsystem::SetSelfDeafened(bool bDeafened)
{
	bSelfDeafened = bDeafened;
	if (bDeafened)
	{
		bSelfMuted = true; // Deafening also mutes
	}
	UE_LOG(LogUWSocial, Log, TEXT("Self deafen set to %s"), bDeafened ? TEXT("true") : TEXT("false"));
}

bool UUWVoiceChatSubsystem::IsSelfMuted() const
{
	return bSelfMuted;
}

bool UUWVoiceChatSubsystem::IsSelfDeafened() const
{
	return bSelfDeafened;
}

void UUWVoiceChatSubsystem::StartPushToTalk()
{
	if (VoiceConfig.ActivationMode != EUWVoiceActivation::PushToTalk)
	{
		return;
	}

	if (bSelfMuted)
	{
		return;
	}

	bPushToTalkActive = true;
}

void UUWVoiceChatSubsystem::StopPushToTalk()
{
	bPushToTalkActive = false;
}

// ========================================================================
// Per-Player Controls
// ========================================================================

void UUWVoiceChatSubsystem::MutePlayer(const FString& PlayerID)
{
	FUWVoiceChatParticipant& Participant = Participants.FindOrAdd(PlayerID);
	if (Participant.PlayerID.IsEmpty())
	{
		Participant.PlayerID = PlayerID;
	}

	Participant.bLocallyMuted = true;
	UpdateParticipantState(PlayerID, EUWVoiceState::Muted);
}

void UUWVoiceChatSubsystem::UnmutePlayer(const FString& PlayerID)
{
	FUWVoiceChatParticipant* Participant = Participants.Find(PlayerID);
	if (!Participant)
	{
		return;
	}

	Participant->bLocallyMuted = false;
	UpdateParticipantState(PlayerID, EUWVoiceState::Idle);
}

void UUWVoiceChatSubsystem::SetPlayerVolume(const FString& PlayerID, float Volume)
{
	FUWVoiceChatParticipant& Participant = Participants.FindOrAdd(PlayerID);
	if (Participant.PlayerID.IsEmpty())
	{
		Participant.PlayerID = PlayerID;
	}

	Participant.VolumeOverride = FMath::Clamp(Volume, 0.0f, 2.0f);
}

bool UUWVoiceChatSubsystem::IsPlayerMuted(const FString& PlayerID) const
{
	const FUWVoiceChatParticipant* Participant = Participants.Find(PlayerID);
	return Participant ? Participant->bLocallyMuted : false;
}

// ========================================================================
// Configuration
// ========================================================================

FUWVoiceChatConfig UUWVoiceChatSubsystem::GetVoiceConfig() const
{
	return VoiceConfig;
}

void UUWVoiceChatSubsystem::SetVoiceConfig(const FUWVoiceChatConfig& Config)
{
	VoiceConfig = Config;
}

void UUWVoiceChatSubsystem::SetActivationMode(EUWVoiceActivation Mode)
{
	VoiceConfig.ActivationMode = Mode;

	if (Mode == EUWVoiceActivation::Disabled)
	{
		bPushToTalkActive = false;
	}
}

// ========================================================================
// Queries
// ========================================================================

TArray<FUWVoiceChatParticipant> UUWVoiceChatSubsystem::GetParticipants() const
{
	TArray<FUWVoiceChatParticipant> Result;
	Participants.GenerateValueArray(Result);
	return Result;
}

bool UUWVoiceChatSubsystem::GetParticipant(const FString& PlayerID, FUWVoiceChatParticipant& OutParticipant) const
{
	const FUWVoiceChatParticipant* Participant = Participants.Find(PlayerID);
	if (!Participant)
	{
		return false;
	}

	OutParticipant = *Participant;
	return true;
}

// ========================================================================
// Internal
// ========================================================================

void UUWVoiceChatSubsystem::UpdateParticipantState(const FString& PlayerID, EUWVoiceState NewState)
{
	FUWVoiceChatParticipant* Participant = Participants.Find(PlayerID);
	if (!Participant)
	{
		return;
	}

	if (Participant->VoiceState != NewState)
	{
		Participant->VoiceState = NewState;
		OnVoiceStateChanged.Broadcast(PlayerID, NewState);
	}
}
