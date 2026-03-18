// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWMusicPlayer.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWMusicPlayer::AUWMusicPlayer()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PlayerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlayerMesh"));
	PlayerMesh->SetupAttachment(Root);
	PlayerMesh->SetCollisionProfileName(TEXT("BlockAll"));

	AudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("AudioComponent"));
	AudioComponent->SetupAttachment(Root);
	AudioComponent->bAutoActivate = false;
	AudioComponent->bIsUISound = false;

	RangeVolume = CreateDefaultSubobject<USphereComponent>(TEXT("RangeVolume"));
	RangeVolume->SetupAttachment(Root);
	RangeVolume->SetSphereRadius(1500.0f);
	RangeVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RangeVolume->SetHiddenInGame(true);
}

void AUWMusicPlayer::BeginPlay()
{
	Super::BeginPlay();

	ConfigureAttenuation();

	AudioComponent->SetVolumeMultiplier(Volume);
	AudioComponent->OnAudioFinished.AddDynamic(this, &AUWMusicPlayer::OnAudioFinished);

	if (bAutoPlay && Playlist.Num() > 0)
	{
		Play();
	}
}

void AUWMusicPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWMusicPlayer, bIsPlaying);
	DOREPLIFETIME(AUWMusicPlayer, CurrentTrackIndex);
}

void AUWMusicPlayer::OnRep_IsPlaying()
{
	if (bIsPlaying)
	{
		PlayCurrentTrack();
	}
	else
	{
		AudioComponent->Stop();
	}
}

void AUWMusicPlayer::OnRep_CurrentTrackIndex()
{
	if (bIsPlaying)
	{
		PlayCurrentTrack();
	}
}

void AUWMusicPlayer::Play()
{
	if (Playlist.Num() == 0)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("MusicPlayer %s: Cannot play, playlist is empty."), *GetName());
		return;
	}

	bIsPlaying = true;
	bIsPaused = false;

	PlayCurrentTrack();

	OnPlaybackStarted.Broadcast();
	K2_OnPlaybackStarted();

	UE_LOG(LogUWObjects, Verbose, TEXT("MusicPlayer %s: Playback started, track %d."),
		*GetName(), CurrentTrackIndex);
}

void AUWMusicPlayer::Stop()
{
	if (!bIsPlaying && !bIsPaused)
	{
		return;
	}

	// Cancel any pending fade-out timer
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(FadeOutTimerHandle);
	}

	if (FadeOutTime > 0.0f && AudioComponent->IsPlaying())
	{
		AudioComponent->FadeOut(FadeOutTime, 0.0f);

		// Set a timer to fully stop after fade completes
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(
				FadeOutTimerHandle,
				[this]()
				{
					AudioComponent->Stop();
					bIsPlaying = false;
					bIsPaused = false;
					OnPlaybackStopped.Broadcast();
					K2_OnPlaybackStopped();
				},
				FadeOutTime,
				false
			);
		}
	}
	else
	{
		AudioComponent->Stop();
		bIsPlaying = false;
		bIsPaused = false;

		OnPlaybackStopped.Broadcast();
		K2_OnPlaybackStopped();
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("MusicPlayer %s: Playback stopping (fade: %.1fs)."),
		*GetName(), FadeOutTime);
}

void AUWMusicPlayer::Pause()
{
	if (!bIsPlaying || bIsPaused)
	{
		return;
	}

	AudioComponent->SetPaused(true);
	bIsPaused = true;

	UE_LOG(LogUWObjects, Verbose, TEXT("MusicPlayer %s: Paused."), *GetName());
}

void AUWMusicPlayer::Resume()
{
	if (!bIsPaused)
	{
		return;
	}

	AudioComponent->SetPaused(false);
	bIsPaused = false;

	UE_LOG(LogUWObjects, Verbose, TEXT("MusicPlayer %s: Resumed."), *GetName());
}

void AUWMusicPlayer::NextTrack()
{
	if (Playlist.Num() == 0)
	{
		return;
	}

	CurrentTrackIndex = GetNextTrackIndex();

	OnTrackChanged.Broadcast(CurrentTrackIndex);
	K2_OnTrackChanged(CurrentTrackIndex);

	if (bIsPlaying)
	{
		PlayCurrentTrack();
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("MusicPlayer %s: Advanced to track %d."),
		*GetName(), CurrentTrackIndex);
}

void AUWMusicPlayer::PreviousTrack()
{
	if (Playlist.Num() == 0)
	{
		return;
	}

	CurrentTrackIndex = (CurrentTrackIndex - 1 + Playlist.Num()) % Playlist.Num();

	OnTrackChanged.Broadcast(CurrentTrackIndex);
	K2_OnTrackChanged(CurrentTrackIndex);

	if (bIsPlaying)
	{
		PlayCurrentTrack();
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("MusicPlayer %s: Went back to track %d."),
		*GetName(), CurrentTrackIndex);
}

void AUWMusicPlayer::SetVolume(float NewVolume)
{
	Volume = FMath::Clamp(NewVolume, 0.0f, 1.0f);
	AudioComponent->SetVolumeMultiplier(Volume);
}

void AUWMusicPlayer::SetPlaybackMode(EUWMusicPlaybackMode NewMode)
{
	PlaybackMode = NewMode;
}

USoundBase* AUWMusicPlayer::GetCurrentTrack() const
{
	if (Playlist.IsValidIndex(CurrentTrackIndex))
	{
		return Playlist[CurrentTrackIndex];
	}
	return nullptr;
}

void AUWMusicPlayer::OnAudioFinished()
{
	if (!bIsPlaying || bIsPaused)
	{
		return;
	}

	switch (PlaybackMode)
	{
	case EUWMusicPlaybackMode::Single:
		// Single: stop after this track
		bIsPlaying = false;
		OnPlaybackStopped.Broadcast();
		K2_OnPlaybackStopped();
		break;

	case EUWMusicPlaybackMode::Loop:
		// Loop: replay the same track
		PlayCurrentTrack();
		break;

	case EUWMusicPlaybackMode::Shuffle:
	case EUWMusicPlaybackMode::Sequential:
		// Advance to next track
		NextTrack();
		break;
	}
}

void AUWMusicPlayer::PlayCurrentTrack()
{
	USoundBase* Sound = GetCurrentTrack();
	if (!Sound)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("MusicPlayer %s: Track %d is null."),
			*GetName(), CurrentTrackIndex);
		return;
	}

	AudioComponent->Stop();
	AudioComponent->SetSound(Sound);

	if (FadeInTime > 0.0f)
	{
		AudioComponent->FadeIn(FadeInTime, Volume);
	}
	else
	{
		AudioComponent->Play();
	}
}

int32 AUWMusicPlayer::GetNextTrackIndex() const
{
	if (Playlist.Num() <= 1)
	{
		return 0;
	}

	switch (PlaybackMode)
	{
	case EUWMusicPlaybackMode::Shuffle:
	{
		// Pick a random index that is different from the current one
		int32 NewIndex = CurrentTrackIndex;
		int32 Attempts = 0;
		while (NewIndex == CurrentTrackIndex && Attempts < 10)
		{
			NewIndex = FMath::RandRange(0, Playlist.Num() - 1);
			++Attempts;
		}
		return NewIndex;
	}

	case EUWMusicPlaybackMode::Sequential:
	default:
		return (CurrentTrackIndex + 1) % Playlist.Num();
	}
}

void AUWMusicPlayer::ConfigureAttenuation()
{
	if (bSpatialize)
	{
		AudioComponent->bAllowSpatialization = true;
		AudioComponent->bOverrideAttenuation = true;

		FSoundAttenuationSettings AttenuationSettings;
		AttenuationSettings.bAttenuate = true;
		AttenuationSettings.FalloffDistance = AttenuationRadius;
		AttenuationSettings.AttenuationShapeExtents = FVector(AttenuationRadius, 0.0f, 0.0f);
		AudioComponent->AttenuationOverrides = AttenuationSettings;

		RangeVolume->SetSphereRadius(AttenuationRadius);
	}
	else
	{
		AudioComponent->bAllowSpatialization = false;
		AudioComponent->bIsUISound = true;
	}
}

void AUWMusicPlayer::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Play")))
	{
		Play();
	}
	else if (SignalName == FName(TEXT("Stop")))
	{
		Stop();
	}
	else if (SignalName == FName(TEXT("Pause")))
	{
		Pause();
	}
	else if (SignalName == FName(TEXT("Resume")))
	{
		Resume();
	}
	else if (SignalName == FName(TEXT("NextTrack")))
	{
		NextTrack();
	}
	else if (SignalName == FName(TEXT("PreviousTrack")))
	{
		PreviousTrack();
	}
	else if (SignalName == FName(TEXT("SetVolume")))
	{
		SetVolume(Payload.Value);
	}
}

void AUWMusicPlayer::Reset()
{
	Super::Reset();

	Stop();
	CurrentTrackIndex = 0;
	bIsPaused = false;
	AudioComponent->SetVolumeMultiplier(Volume);
}
