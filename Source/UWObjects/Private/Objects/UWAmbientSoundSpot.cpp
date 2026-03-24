// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWAmbientSoundSpot.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWAmbientSoundSpot::AUWAmbientSoundSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	AudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("AudioComponent"));
	AudioComponent->SetupAttachment(Root);
	AudioComponent->bAutoActivate = false;
	AudioComponent->bIsUISound = false;
	AudioComponent->bAllowSpatialization = true;
}

void AUWAmbientSoundSpot::BeginPlay()
{
	Super::BeginPlay();

	ConfigureAudioComponent();

	if (bAutoPlay && SoundAsset)
	{
		Play();
	}
}

void AUWAmbientSoundSpot::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWAmbientSoundSpot, bIsPlaying);
}

void AUWAmbientSoundSpot::OnRep_IsPlaying()
{
	if (bIsPlaying)
	{
		if (!AudioComponent->IsPlaying())
		{
			ConfigureAudioComponent();
			AudioComponent->Play();
		}
	}
	else
	{
		AudioComponent->Stop();
	}
}

void AUWAmbientSoundSpot::ConfigureAudioComponent()
{
	if (!AudioComponent)
	{
		return;
	}

	if (SoundAsset)
	{
		AudioComponent->SetSound(SoundAsset);
	}

	AudioComponent->SetVolumeMultiplier(Volume);
	AudioComponent->SetPitchMultiplier(Pitch);

	if (AttenuationSettings)
	{
		AudioComponent->AttenuationSettings = AttenuationSettings;
	}

	// Spatialization is always enabled for ambient sounds
	AudioComponent->bAllowSpatialization = true;
	AudioComponent->bIsUISound = false;
}

void AUWAmbientSoundSpot::Play()
{
	if (!SoundAsset)
	{
		UE_LOG(LogUWObjects, Warning, TEXT("AmbientSoundSpot %s: No sound asset set"), *GetName());
		return;
	}

	bIsPlaying = true;

	ConfigureAudioComponent();
	AudioComponent->Play();

	K2_OnSoundStarted();

	UE_LOG(LogUWObjects, Verbose, TEXT("AmbientSoundSpot %s: Playing"), *GetName());
}

void AUWAmbientSoundSpot::Stop()
{
	bIsPlaying = false;

	if (AudioComponent)
	{
		AudioComponent->Stop();
	}

	K2_OnSoundStopped();

	UE_LOG(LogUWObjects, Verbose, TEXT("AmbientSoundSpot %s: Stopped"), *GetName());
}

void AUWAmbientSoundSpot::SetVolume(float NewVolume)
{
	Volume = FMath::Clamp(NewVolume, 0.0f, 2.0f);

	if (AudioComponent)
	{
		AudioComponent->SetVolumeMultiplier(Volume);
	}
}

void AUWAmbientSoundSpot::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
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
	else if (SignalName == FName(TEXT("SetVolume")))
	{
		SetVolume(Payload.Value);
	}
	else if (SignalName == FName(TEXT("Toggle")))
	{
		if (bIsPlaying)
		{
			Stop();
		}
		else
		{
			Play();
		}
	}
}

void AUWAmbientSoundSpot::Reset()
{
	Super::Reset();

	Stop();

	if (bAutoPlay && SoundAsset)
	{
		Play();
	}
}
