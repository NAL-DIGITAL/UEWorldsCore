// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWMusicZone.h"
#include "Components/AudioComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWMusicZone::AUWMusicZone()
{
	bReplicates = true;

	MusicAudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("MusicAudioComponent"));
	MusicAudioComponent->SetupAttachment(RootComponent);
	MusicAudioComponent->bAutoActivate = false;
	MusicAudioComponent->bIsUISound = true; // Non-spatialized by default (ambient music)
	MusicAudioComponent->bAllowSpatialization = false;
}

void AUWMusicZone::BeginPlay()
{
	Super::BeginPlay();

	OnActorEntered.AddDynamic(this, &AUWMusicZone::HandleActorEntered);
	OnActorExited.AddDynamic(this, &AUWMusicZone::HandleActorExited);

	// Set the music asset
	if (MusicAsset)
	{
		MusicAudioComponent->SetSound(MusicAsset);
	}

	MusicAudioComponent->SetVolumeMultiplier(0.0f); // Start silent
}

void AUWMusicZone::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (MusicAudioComponent && MusicAudioComponent->IsPlaying())
	{
		MusicAudioComponent->Stop();
	}

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(FadeOutTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void AUWMusicZone::HandleActorEntered(AUWZone* Zone, AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	// Music zones operate locally (each client handles their own music)
	if (!IsLocalPlayer(Actor))
	{
		return;
	}

	PlayersInZone++;

	// Cancel any pending fade-out
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(FadeOutTimerHandle);
	}

	StartMusic();

	OnMusicStarted.Broadcast(this, Actor);
	K2_OnMusicStarted(Actor);

	UE_LOG(LogUWObjects, Verbose, TEXT("MusicZone %s: Player entered, starting music (priority: %d)"),
		*GetName(), Priority);
}

void AUWMusicZone::HandleActorExited(AUWZone* Zone, AActor* Actor)
{
	if (!Actor)
	{
		return;
	}

	if (!IsLocalPlayer(Actor))
	{
		return;
	}

	PlayersInZone = FMath::Max(0, PlayersInZone - 1);

	if (PlayersInZone <= 0)
	{
		StopMusic();

		OnMusicStopped.Broadcast(this, Actor);
		K2_OnMusicStopped(Actor);

		UE_LOG(LogUWObjects, Verbose, TEXT("MusicZone %s: Player exited, stopping music"), *GetName());
	}
}

bool AUWMusicZone::IsLocalPlayer(AActor* Actor) const
{
	if (!Actor)
	{
		return false;
	}

	APawn* Pawn = Cast<APawn>(Actor);
	if (!Pawn)
	{
		return false;
	}

	APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (!PC)
	{
		return false;
	}

	return PC->IsLocalController();
}

void AUWMusicZone::StartMusic()
{
	if (!MusicAsset || !MusicAudioComponent)
	{
		return;
	}

	if (!MusicAudioComponent->IsPlaying())
	{
		MusicAudioComponent->SetSound(MusicAsset);

		if (bLoop)
		{
			// For looping, we need to set the sound to loop
			// AudioComponent handles this via the sound asset or explicit setting
		}

		MusicAudioComponent->Play();
	}

	// Fade in
	if (FadeInTime > 0.0f)
	{
		MusicAudioComponent->FadeIn(FadeInTime, Volume);
	}
	else
	{
		MusicAudioComponent->SetVolumeMultiplier(Volume);
	}
}

void AUWMusicZone::StopMusic()
{
	if (!MusicAudioComponent || !MusicAudioComponent->IsPlaying())
	{
		return;
	}

	if (FadeOutTime > 0.0f)
	{
		MusicAudioComponent->FadeOut(FadeOutTime, 0.0f);

		// Schedule actual stop after fade
		if (GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(
				FadeOutTimerHandle,
				[this]()
				{
					if (MusicAudioComponent)
					{
						MusicAudioComponent->Stop();
					}
				},
				FadeOutTime,
				false
			);
		}
	}
	else
	{
		MusicAudioComponent->Stop();
	}
}

bool AUWMusicZone::IsMusicPlaying() const
{
	return MusicAudioComponent && MusicAudioComponent->IsPlaying();
}

void AUWMusicZone::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Play")))
	{
		StartMusic();
	}
	else if (SignalName == FName(TEXT("Stop")))
	{
		StopMusic();
	}
	else if (SignalName == FName(TEXT("SetVolume")))
	{
		Volume = FMath::Clamp(Payload.Value, 0.0f, 1.0f);
		if (MusicAudioComponent && MusicAudioComponent->IsPlaying())
		{
			MusicAudioComponent->SetVolumeMultiplier(Volume);
		}
	}
}

void AUWMusicZone::Reset()
{
	Super::Reset();

	PlayersInZone = 0;
	StopMusic();

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(FadeOutTimerHandle);
	}
}
