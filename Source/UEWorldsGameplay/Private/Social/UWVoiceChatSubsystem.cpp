// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWVoiceChatSubsystem.h"
#include "Social/UWSocialSubsystem.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UUWVoiceChatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Default to proximity channel
	JoinedChannels.Add(EUWVoiceChannel::Proximity);
}

void UUWVoiceChatSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ProximityUpdateTimer);
	}

	DisconnectVoice();
	Super::Deinitialize();
}

bool UUWVoiceChatSubsystem::ConnectVoice()
{
	if (bIsConnected)
	{
		return true;
	}

	// TODO: Connect to actual voice server (Vivox, Agora, custom, etc.)
	bIsConnected = true;

	// Start proximity update timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			ProximityUpdateTimer,
			this,
			&UUWVoiceChatSubsystem::UpdateProximityVolumes,
			0.1f, // 10 times per second
			true
		);
	}

	return true;
}

void UUWVoiceChatSubsystem::DisconnectVoice()
{
	if (!bIsConnected)
	{
		return;
	}

	// End any active call
	if (CurrentCall.bIsActive)
	{
		EndCall();
	}

	// Clear participants
	Participants.Empty();

	// Stop proximity timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ProximityUpdateTimer);
	}

	bIsConnected = false;
	bIsSpeaking = false;

	// TODO: Disconnect from actual voice server
}

bool UUWVoiceChatSubsystem::JoinChannel(EUWVoiceChannel Channel)
{
	if (!bIsConnected)
	{
		return false;
	}

	JoinedChannels.Add(Channel);
	CurrentChannel = Channel;

	// TODO: Send to server
	return true;
}

bool UUWVoiceChatSubsystem::LeaveChannel(EUWVoiceChannel Channel)
{
	if (!JoinedChannels.Contains(Channel))
	{
		return false;
	}

	JoinedChannels.Remove(Channel);

	// Switch to proximity if we left the current channel
	if (CurrentChannel == Channel)
	{
		CurrentChannel = EUWVoiceChannel::Proximity;
	}

	// TODO: Send to server
	return true;
}

bool UUWVoiceChatSubsystem::IsInChannel(EUWVoiceChannel Channel) const
{
	return JoinedChannels.Contains(Channel);
}

void UUWVoiceChatSubsystem::StartSpeaking()
{
	if (!bIsConnected || bIsSelfMuted)
	{
		return;
	}

	if (VoiceSettings.VoiceMode != EUWVoiceMode::PushToTalk)
	{
		return;
	}

	if (!bIsSpeaking)
	{
		bIsSpeaking = true;
		OnLocalSpeakingChanged.Broadcast(true);
		// TODO: Activate microphone transmission
	}
}

void UUWVoiceChatSubsystem::StopSpeaking()
{
	if (VoiceSettings.VoiceMode != EUWVoiceMode::PushToTalk)
	{
		return;
	}

	if (bIsSpeaking)
	{
		bIsSpeaking = false;
		OnLocalSpeakingChanged.Broadcast(false);
		// TODO: Deactivate microphone transmission
	}
}

void UUWVoiceChatSubsystem::MuteSelf()
{
	bIsSelfMuted = true;
	if (bIsSpeaking)
	{
		bIsSpeaking = false;
		OnLocalSpeakingChanged.Broadcast(false);
	}
	// TODO: Send to server
}

void UUWVoiceChatSubsystem::UnmuteSelf()
{
	bIsSelfMuted = false;
	// TODO: Send to server
}

void UUWVoiceChatSubsystem::Deafen()
{
	bIsDeafened = true;
	// Mute all incoming audio
	// TODO: Implement actual audio muting
}

void UUWVoiceChatSubsystem::Undeafen()
{
	bIsDeafened = false;
}

void UUWVoiceChatSubsystem::MutePlayer(const FString& PlayerID)
{
	MutedPlayers.Add(PlayerID);

	if (FUWVoiceParticipant* Participant = Participants.Find(PlayerID))
	{
		Participant->bLocallyMuted = true;
		OnVoiceParticipantStateChanged.Broadcast(PlayerID, EUWSpeakerState::Muted);
	}
}

void UUWVoiceChatSubsystem::UnmutePlayer(const FString& PlayerID)
{
	MutedPlayers.Remove(PlayerID);

	if (FUWVoiceParticipant* Participant = Participants.Find(PlayerID))
	{
		Participant->bLocallyMuted = false;
		OnVoiceParticipantStateChanged.Broadcast(PlayerID, Participant->State);
	}
}

bool UUWVoiceChatSubsystem::IsPlayerMuted(const FString& PlayerID) const
{
	return MutedPlayers.Contains(PlayerID);
}

void UUWVoiceChatSubsystem::SetPlayerVolume(const FString& PlayerID, float Volume)
{
	PlayerVolumes.Add(PlayerID, FMath::Clamp(Volume, 0.0f, 2.0f));

	if (FUWVoiceParticipant* Participant = Participants.Find(PlayerID))
	{
		Participant->Volume = Volume;
	}
}

float UUWVoiceChatSubsystem::GetPlayerVolume(const FString& PlayerID) const
{
	if (const float* Volume = PlayerVolumes.Find(PlayerID))
	{
		return *Volume;
	}
	return 1.0f;
}

TArray<FUWVoiceParticipant> UUWVoiceChatSubsystem::GetParticipants() const
{
	TArray<FUWVoiceParticipant> Result;
	Participants.GenerateValueArray(Result);
	return Result;
}

TArray<FUWVoiceParticipant> UUWVoiceChatSubsystem::GetParticipantsInRange() const
{
	TArray<FUWVoiceParticipant> InRange;

	float Range = bInVoiceZone && CurrentVoiceZone.RangeOverride > 0
		? CurrentVoiceZone.RangeOverride
		: VoiceSettings.ProximityRange;

	for (const auto& Pair : Participants)
	{
		if (Pair.Value.Distance <= Range)
		{
			InRange.Add(Pair.Value);
		}
	}

	return InRange;
}

TArray<FUWVoiceParticipant> UUWVoiceChatSubsystem::GetSpeakingParticipants() const
{
	TArray<FUWVoiceParticipant> Speaking;

	for (const auto& Pair : Participants)
	{
		if (Pair.Value.State == EUWSpeakerState::Speaking)
		{
			Speaking.Add(Pair.Value);
		}
	}

	return Speaking;
}

bool UUWVoiceChatSubsystem::GetParticipant(const FString& PlayerID, FUWVoiceParticipant& OutParticipant) const
{
	if (const FUWVoiceParticipant* Participant = Participants.Find(PlayerID))
	{
		OutParticipant = *Participant;
		return true;
	}
	return false;
}

bool UUWVoiceChatSubsystem::StartCall(const FString& PlayerID)
{
	if (!bIsConnected)
	{
		return false;
	}

	if (CurrentCall.bIsActive)
	{
		return false;
	}

	// Check if blocked
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (SocialSubsystem->IsPlayerBlocked(PlayerID))
		{
			return false;
		}
	}

	// Create outgoing call
	CurrentCall.CallID = FGuid::NewGuid().ToString();
	CurrentCall.bIsIncoming = false;
	CurrentCall.StartTime = FDateTime::Now();
	CurrentCall.bIsActive = false; // Not active until accepted

	// TODO: Get profile for other participant
	CurrentCall.OtherParticipant.PlayerID = PlayerID;

	// TODO: Send call request to server
	return true;
}

bool UUWVoiceChatSubsystem::AcceptCall(const FString& CallID)
{
	int32 Index = IncomingCalls.IndexOfByPredicate([&CallID](const FUWPrivateCall& C) {
		return C.CallID == CallID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	// End any current call
	if (CurrentCall.bIsActive)
	{
		EndCall();
	}

	CurrentCall = IncomingCalls[Index];
	CurrentCall.bIsActive = true;
	CurrentCall.StartTime = FDateTime::Now();
	IncomingCalls.RemoveAt(Index);

	// TODO: Accept call on server
	return true;
}

bool UUWVoiceChatSubsystem::DeclineCall(const FString& CallID)
{
	int32 Index = IncomingCalls.IndexOfByPredicate([&CallID](const FUWPrivateCall& C) {
		return C.CallID == CallID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	FString DeclinedCallID = IncomingCalls[Index].CallID;
	IncomingCalls.RemoveAt(Index);

	OnCallEnded.Broadcast(DeclinedCallID);

	// TODO: Decline call on server
	return true;
}

bool UUWVoiceChatSubsystem::EndCall()
{
	if (!CurrentCall.bIsActive)
	{
		return false;
	}

	FString EndedCallID = CurrentCall.CallID;
	CurrentCall = FUWPrivateCall();

	OnCallEnded.Broadcast(EndedCallID);

	// TODO: End call on server
	return true;
}

void UUWVoiceChatSubsystem::SetVoiceSettings(const FUWVoiceSettings& Settings)
{
	VoiceSettings = Settings;
	// TODO: Apply settings to voice system
}

void UUWVoiceChatSubsystem::SetVoiceMode(EUWVoiceMode Mode)
{
	VoiceSettings.VoiceMode = Mode;

	// Handle mode transitions
	switch (Mode)
	{
	case EUWVoiceMode::AlwaysOn:
		if (!bIsSelfMuted)
		{
			bIsSpeaking = true;
			OnLocalSpeakingChanged.Broadcast(true);
		}
		break;

	case EUWVoiceMode::Muted:
		bIsSpeaking = false;
		OnLocalSpeakingChanged.Broadcast(false);
		break;

	default:
		break;
	}
}

void UUWVoiceChatSubsystem::SetMicrophoneVolume(float Volume)
{
	VoiceSettings.MicrophoneVolume = FMath::Clamp(Volume, 0.0f, 2.0f);
	// TODO: Apply to audio system
}

void UUWVoiceChatSubsystem::SetMasterVolume(float Volume)
{
	VoiceSettings.MasterVolume = FMath::Clamp(Volume, 0.0f, 1.0f);
	// TODO: Apply to audio system
}

TArray<FString> UUWVoiceChatSubsystem::GetAvailableInputDevices() const
{
	// TODO: Get actual devices from audio system
	TArray<FString> Devices;
	Devices.Add(TEXT("Default"));
	return Devices;
}

TArray<FString> UUWVoiceChatSubsystem::GetAvailableOutputDevices() const
{
	// TODO: Get actual devices from audio system
	TArray<FString> Devices;
	Devices.Add(TEXT("Default"));
	return Devices;
}

void UUWVoiceChatSubsystem::SetInputDevice(const FString& DeviceName)
{
	VoiceSettings.InputDevice = DeviceName;
	// TODO: Apply to audio system
}

void UUWVoiceChatSubsystem::SetOutputDevice(const FString& DeviceName)
{
	VoiceSettings.OutputDevice = DeviceName;
	// TODO: Apply to audio system
}

void UUWVoiceChatSubsystem::EnterVoiceZone(const FUWVoiceZone& Zone)
{
	CurrentVoiceZone = Zone;
	bInVoiceZone = true;

	// Apply zone overrides
	if (Zone.ChannelOverride != CurrentChannel)
	{
		JoinChannel(Zone.ChannelOverride);
	}

	OnEnteredVoiceZone.Broadcast(Zone);
}

void UUWVoiceChatSubsystem::ExitVoiceZone()
{
	if (!bInVoiceZone)
	{
		return;
	}

	// Restore default channel
	if (CurrentVoiceZone.ChannelOverride != EUWVoiceChannel::Proximity)
	{
		LeaveChannel(CurrentVoiceZone.ChannelOverride);
		CurrentChannel = EUWVoiceChannel::Proximity;
	}

	CurrentVoiceZone = FUWVoiceZone();
	bInVoiceZone = false;

	OnLeftVoiceZone.Broadcast();
}

bool UUWVoiceChatSubsystem::GetCurrentVoiceZone(FUWVoiceZone& OutZone) const
{
	if (bInVoiceZone)
	{
		OutZone = CurrentVoiceZone;
		return true;
	}
	return false;
}

void UUWVoiceChatSubsystem::UpdateLocalPosition(FVector Position, FRotator Rotation)
{
	LocalPosition = Position;
	LocalRotation = Rotation;

	// TODO: Send position update to server for 3D audio
}

float UUWVoiceChatSubsystem::CalculateProximityVolume(float Distance) const
{
	float Range = bInVoiceZone && CurrentVoiceZone.RangeOverride > 0
		? CurrentVoiceZone.RangeOverride
		: VoiceSettings.ProximityRange;

	float FalloffStart = VoiceSettings.ProximityFalloffStart;

	if (Distance <= FalloffStart)
	{
		return 1.0f;
	}

	if (Distance >= Range)
	{
		return 0.0f;
	}

	// Linear falloff between FalloffStart and Range
	float FalloffRange = Range - FalloffStart;
	float FalloffDistance = Distance - FalloffStart;
	return 1.0f - (FalloffDistance / FalloffRange);
}

void UUWVoiceChatSubsystem::UpdateProximityVolumes()
{
	if (!bIsConnected || CurrentChannel != EUWVoiceChannel::Proximity)
	{
		return;
	}

	// Voice zones with isolation only play voices from same zone
	bool bZoneIsolated = bInVoiceZone && CurrentVoiceZone.bIsolated;

	for (auto& Pair : Participants)
	{
		FUWVoiceParticipant& Participant = Pair.Value;

		// Calculate distance
		Participant.Distance = FVector::Dist(LocalPosition, Participant.Position);

		// Calculate volume
		float ProximityVolume = CalculateProximityVolume(Participant.Distance);

		// Apply player-specific volume override
		float PlayerVolumeMultiplier = GetPlayerVolume(Participant.PlayerID);

		// Apply master volume
		float FinalVolume = ProximityVolume * PlayerVolumeMultiplier * VoiceSettings.MasterVolume;

		// Apply zone isolation
		if (bZoneIsolated)
		{
			// TODO: Check if participant is in same zone
			// For now, assume they are
		}

		// Apply to audio (if muted, volume is 0)
		if (Participant.bLocallyMuted || Participant.bGloballyMuted || bIsDeafened)
		{
			FinalVolume = 0.0f;
		}

		// TODO: Apply volume to actual audio source
		Participant.Volume = FinalVolume;
	}
}

void UUWVoiceChatSubsystem::HandleParticipantUpdate(const FUWVoiceParticipant& Participant)
{
	bool bIsNew = !Participants.Contains(Participant.PlayerID);

	// Check if blocked
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (SocialSubsystem->IsPlayerBlocked(Participant.PlayerID))
		{
			return;
		}
	}

	FUWVoiceParticipant& StoredParticipant = Participants.FindOrAdd(Participant.PlayerID);
	StoredParticipant = Participant;

	// Preserve local mute status
	StoredParticipant.bLocallyMuted = MutedPlayers.Contains(Participant.PlayerID);

	// Apply stored volume override
	if (const float* Volume = PlayerVolumes.Find(Participant.PlayerID))
	{
		StoredParticipant.Volume = *Volume;
	}

	if (bIsNew)
	{
		OnVoiceParticipantJoined.Broadcast(StoredParticipant);
	}

	// Broadcast speaking level updates
	if (StoredParticipant.State == EUWSpeakerState::Speaking)
	{
		OnVoiceParticipantSpeaking.Broadcast(Participant.PlayerID, Participant.SpeakingLevel);
	}
}

void UUWVoiceChatSubsystem::HandleParticipantLeft(const FString& PlayerID)
{
	if (Participants.Remove(PlayerID) > 0)
	{
		OnVoiceParticipantLeft.Broadcast(PlayerID);
	}
}

void UUWVoiceChatSubsystem::HandleIncomingCall(const FUWPrivateCall& Call)
{
	// Check if blocked
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (SocialSubsystem->IsPlayerBlocked(Call.OtherParticipant.PlayerID))
		{
			return;
		}
	}

	IncomingCalls.Add(Call);
	OnIncomingCall.Broadcast(Call);
}
