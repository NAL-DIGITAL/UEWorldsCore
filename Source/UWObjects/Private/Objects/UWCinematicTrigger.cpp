// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWCinematicTrigger.h"
#include "Character/UWCharacter.h"
#include "LevelSequenceActor.h"
#include "LevelSequencePlayer.h"
#include "UEWorldsGameplay.h"

AUWCinematicTrigger::AUWCinematicTrigger()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
}

void AUWCinematicTrigger::PlayCinematic(AUWCharacter* TriggeringPlayer)
{
	if (!IsActive())
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("CinematicTrigger %s: Cannot play - not active"), *GetName());
		return;
	}

	if (bIsPlaying)
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("CinematicTrigger %s: Cinematic already playing"), *GetName());
		return;
	}

	if (SequenceAsset.IsNull())
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("CinematicTrigger %s: No sequence asset assigned"), *GetName());
		return;
	}

	TriggeringPlayerRef = TriggeringPlayer;

	if (bMulticastPlayback && HasAuthority())
	{
		Multicast_PlayCinematic();
	}
	else
	{
		if (!CreateSequencePlayer())
		{
			return;
		}

		bIsPlaying = true;

		if (bLockInput)
		{
			SetInputLocked(true);
		}

		SequencePlayer->Play();

		UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("CinematicTrigger %s: Playing cinematic"), *GetName());
		K2_OnCinematicStarted(TriggeringPlayer);
	}
}

void AUWCinematicTrigger::StopCinematic()
{
	if (!bIsPlaying)
	{
		return;
	}

	if (SequencePlayer)
	{
		SequencePlayer->Stop();
	}

	OnSequenceFinished();
}

void AUWCinematicTrigger::Multicast_PlayCinematic_Implementation()
{
	if (!CreateSequencePlayer())
	{
		return;
	}

	bIsPlaying = true;

	if (bLockInput)
	{
		SetInputLocked(true);
	}

	SequencePlayer->Play();

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("CinematicTrigger %s: Multicast playing cinematic"), *GetName());
	K2_OnCinematicStarted(TriggeringPlayerRef.Get());
}

bool AUWCinematicTrigger::CreateSequencePlayer()
{
	ULevelSequence* Sequence = SequenceAsset.LoadSynchronous();
	if (!Sequence)
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("CinematicTrigger %s: Failed to load sequence asset"), *GetName());
		return false;
	}

	ALevelSequenceActor* SequenceActor = nullptr;
	FMovieSceneSequencePlaybackSettings PlaybackSettings;
	PlaybackSettings.bAutoPlay = false;
	PlaybackSettings.bPauseAtEnd = false;

	SequencePlayer = ULevelSequencePlayer::CreateLevelSequencePlayer(
		GetWorld(),
		Sequence,
		PlaybackSettings,
		SequenceActor
	);

	if (!SequencePlayer)
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("CinematicTrigger %s: Failed to create sequence player"), *GetName());
		return false;
	}

	SequencePlayer->OnFinished.AddDynamic(this, &AUWCinematicTrigger::OnSequenceFinished);

	return true;
}

void AUWCinematicTrigger::OnSequenceFinished()
{
	bIsPlaying = false;

	if (bLockInput)
	{
		SetInputLocked(false);
	}

	OnCinematicFinished.Broadcast(this);
	K2_OnCinematicFinished();

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = TEXT("CinematicFinished");
	Payload.RelatedActor = TriggeringPlayerRef.Get();
	SendSignal(TEXT("CinematicFinished"), Payload);

	UE_LOG(LogUEWorldsGameplay, Verbose, TEXT("CinematicTrigger %s: Cinematic finished"), *GetName());

	TriggeringPlayerRef.Reset();
}

void AUWCinematicTrigger::SetInputLocked(bool bLocked)
{
	AUWCharacter* Player = TriggeringPlayerRef.Get();
	if (!Player)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Player->GetController());
	if (!PC)
	{
		return;
	}

	if (bLocked)
	{
		PC->SetIgnoreMoveInput(true);
		PC->SetIgnoreLookInput(true);
	}
	else
	{
		PC->ResetIgnoreMoveInput();
		PC->ResetIgnoreLookInput();
	}
}
