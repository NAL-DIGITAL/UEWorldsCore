// Copyright NALWorlds Team. All Rights Reserved.

#include "Environment/UWBGMSubsystem.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "UEWorldsGameplay.h"

// ========== UTickableWorldSubsystem ==========

void UUWBGMSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UE_LOG(LogUWEnvironment, Verbose, TEXT("BGMSubsystem: Initialized"));
}

void UUWBGMSubsystem::Deinitialize()
{
	// Stop and destroy all audio components
	for (auto& Pair : Layers)
	{
		FUWBGMLayerState& State = Pair.Value;
		if (State.AudioComponent)
		{
			State.AudioComponent->Stop();
			State.AudioComponent->DestroyComponent();
			State.AudioComponent = nullptr;
		}
		if (State.FadingOutComponent)
		{
			State.FadingOutComponent->Stop();
			State.FadingOutComponent->DestroyComponent();
			State.FadingOutComponent = nullptr;
		}
	}
	Layers.Empty();

	UE_LOG(LogUWEnvironment, Verbose, TEXT("BGMSubsystem: Deinitialized"));

	Super::Deinitialize();
}

void UUWBGMSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Process crossfades on all active layers
	for (auto& Pair : Layers)
	{
		FUWBGMLayerState& State = Pair.Value;

		if (!State.bIsCrossfading)
		{
			continue;
		}

		State.CrossfadeTimeRemaining -= DeltaTime;

		if (State.CrossfadeTimeRemaining <= 0.0f)
		{
			// Crossfade complete
			State.bIsCrossfading = false;
			State.CrossfadeTimeRemaining = 0.0f;

			// Destroy the fading-out component
			if (State.FadingOutComponent)
			{
				CleanupAudioComponent(State.FadingOutComponent);
				State.FadingOutComponent = nullptr;
			}

			// Ensure the new track is at full layer volume
			ApplyVolume(State);
		}
		else
		{
			// Interpolate: fade out the old, fade in the new
			const float Alpha = 1.0f - (State.CrossfadeTimeRemaining / State.CrossfadeTimeTotal);
			const float SmoothedAlpha = FMath::SmoothStep(0.0f, 1.0f, Alpha);

			const float EffectiveMaster = MasterVolume;
			const float LayerVol = State.LayerVolume;

			// Fade in the new track
			if (State.AudioComponent && State.ActiveTrackData)
			{
				const float TrackVol = State.ActiveTrackData->Volume;
				const float TargetVolume = TrackVol * LayerVol * EffectiveMaster;
				State.AudioComponent->SetVolumeMultiplier(TargetVolume * SmoothedAlpha);
			}

			// Fade out the old track
			if (State.FadingOutComponent)
			{
				// We don't have the old track data pointer anymore, so we use the component's
				// current volume as the base and fade toward zero
				const float FadeOutVolume = LayerVol * EffectiveMaster * (1.0f - SmoothedAlpha);
				State.FadingOutComponent->SetVolumeMultiplier(FadeOutVolume);
			}
		}
	}
}

TStatId UUWBGMSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWBGMSubsystem, STATGROUP_Tickables);
}

// ========== Playback ==========

void UUWBGMSubsystem::PlayTrack(const UUWBGMTrackData* TrackData, float CrossfadeTime)
{
	if (!TrackData)
	{
		UE_LOG(LogUWEnvironment, Warning, TEXT("BGMSubsystem: PlayTrack called with null TrackData"));
		return;
	}

	if (!TrackData->Layer.IsValid())
	{
		UE_LOG(LogUWEnvironment, Warning, TEXT("BGMSubsystem: TrackData '%s' has no valid Layer tag"), *TrackData->TrackID.ToString());
		return;
	}

	USoundBase* Sound = TrackData->Track.LoadSynchronous();
	if (!Sound)
	{
		UE_LOG(LogUWEnvironment, Warning, TEXT("BGMSubsystem: Failed to load sound for track '%s'"), *TrackData->TrackID.ToString());
		return;
	}

	const FGameplayTag LayerTag = TrackData->Layer;
	const float EffectiveCrossfade = ResolveCrossfadeTime(CrossfadeTime, TrackData);

	FUWBGMLayerState& State = Layers.FindOrAdd(LayerTag);
	const UUWBGMTrackData* OldTrack = State.ActiveTrackData;

	// If the same track is already playing, skip
	if (OldTrack == TrackData && State.AudioComponent && State.AudioComponent->IsPlaying())
	{
		UE_LOG(LogUWEnvironment, Verbose, TEXT("BGMSubsystem: Track '%s' already playing on layer '%s'"),
			*TrackData->TrackID.ToString(), *LayerTag.ToString());
		return;
	}

	// Priority check: if an existing track has higher priority, reject
	if (OldTrack && OldTrack->Priority > TrackData->Priority && State.AudioComponent && State.AudioComponent->IsPlaying())
	{
		UE_LOG(LogUWEnvironment, Verbose, TEXT("BGMSubsystem: Track '%s' (priority %d) blocked by '%s' (priority %d) on layer '%s'"),
			*TrackData->TrackID.ToString(), TrackData->Priority,
			*OldTrack->TrackID.ToString(), OldTrack->Priority,
			*LayerTag.ToString());
		return;
	}

	// Move current audio component to fade-out slot if crossfading
	if (State.AudioComponent && State.AudioComponent->IsPlaying() && EffectiveCrossfade > 0.0f)
	{
		// Clean up any previous fading-out component
		if (State.FadingOutComponent)
		{
			CleanupAudioComponent(State.FadingOutComponent);
		}
		State.FadingOutComponent = State.AudioComponent;
		State.AudioComponent = nullptr;
		State.bIsCrossfading = true;
		State.CrossfadeTimeRemaining = EffectiveCrossfade;
		State.CrossfadeTimeTotal = EffectiveCrossfade;
	}
	else if (State.AudioComponent)
	{
		// Instant switch: stop old immediately
		State.AudioComponent->Stop();
		State.AudioComponent->DestroyComponent();
		State.AudioComponent = nullptr;
	}

	// Create new audio component and start playing
	UAudioComponent* NewComp = CreateAudioComponent();
	if (!NewComp)
	{
		UE_LOG(LogUWEnvironment, Error, TEXT("BGMSubsystem: Failed to create AudioComponent for track '%s'"), *TrackData->TrackID.ToString());
		return;
	}

	NewComp->SetSound(Sound);
	NewComp->bIsUISound = true; // BGM should not be spatialized
	NewComp->bAllowSpatialization = false;
	NewComp->bAutoDestroy = false;

	// Set initial volume (zero if crossfading, full if instant)
	if (State.bIsCrossfading)
	{
		NewComp->SetVolumeMultiplier(0.0f);
	}
	else
	{
		NewComp->SetVolumeMultiplier(TrackData->Volume * State.LayerVolume * MasterVolume);
	}

	NewComp->Play();

	if (!TrackData->bLoop)
	{
		// Non-looping: handled by the sound asset itself (SoundWave or SoundCue)
		// but we also hint via the component
	}

	State.AudioComponent = NewComp;
	State.ActiveTrackData = TrackData;

	// Initialize layer volume if this is a fresh layer
	if (!Layers.Contains(LayerTag))
	{
		State.LayerVolume = 1.0f;
	}

	// Broadcast event
	OnTrackChanged.Broadcast(LayerTag, OldTrack, TrackData);

	UE_LOG(LogUWEnvironment, Log, TEXT("BGMSubsystem: Playing '%s' on layer '%s' (crossfade=%.1fs, priority=%d)"),
		*TrackData->TrackID.ToString(), *LayerTag.ToString(), EffectiveCrossfade, TrackData->Priority);
}

void UUWBGMSubsystem::StopLayer(FGameplayTag Layer, float FadeOutTime)
{
	FUWBGMLayerState* State = Layers.Find(Layer);
	if (!State)
	{
		return;
	}

	const float EffectiveFade = (FadeOutTime >= 0.0f) ? FadeOutTime : DefaultCrossfadeDuration;
	const UUWBGMTrackData* OldTrack = State->ActiveTrackData;

	if (State->AudioComponent)
	{
		if (EffectiveFade > 0.0f && State->AudioComponent->IsPlaying())
		{
			// Fade out via crossfade mechanism (new track = none)
			if (State->FadingOutComponent)
			{
				CleanupAudioComponent(State->FadingOutComponent);
			}
			State->FadingOutComponent = State->AudioComponent;
			State->AudioComponent = nullptr;
			State->ActiveTrackData = nullptr;
			State->bIsCrossfading = true;
			State->CrossfadeTimeRemaining = EffectiveFade;
			State->CrossfadeTimeTotal = EffectiveFade;
		}
		else
		{
			State->AudioComponent->Stop();
			State->AudioComponent->DestroyComponent();
			State->AudioComponent = nullptr;
			State->ActiveTrackData = nullptr;
			State->bIsCrossfading = false;
		}
	}

	if (OldTrack)
	{
		OnTrackChanged.Broadcast(Layer, OldTrack, nullptr);
		UE_LOG(LogUWEnvironment, Log, TEXT("BGMSubsystem: Stopping layer '%s' (fade=%.1fs)"), *Layer.ToString(), EffectiveFade);
	}
}

void UUWBGMSubsystem::StopAll(float FadeOutTime)
{
	TArray<FGameplayTag> LayerTags;
	Layers.GetKeys(LayerTags);

	for (const FGameplayTag& Tag : LayerTags)
	{
		StopLayer(Tag, FadeOutTime);
	}
}

void UUWBGMSubsystem::CrossfadeTo(const UUWBGMTrackData* TrackData, float CrossfadeTime)
{
	// CrossfadeTo is functionally the same as PlayTrack; the crossfade logic
	// is handled inside PlayTrack when an existing track is playing.
	PlayTrack(TrackData, CrossfadeTime);
}

// ========== Volume ==========

void UUWBGMSubsystem::SetLayerVolume(FGameplayTag Layer, float Volume)
{
	const float ClampedVolume = FMath::Clamp(Volume, 0.0f, 1.0f);

	FUWBGMLayerState& State = Layers.FindOrAdd(Layer);
	State.LayerVolume = ClampedVolume;

	// Apply immediately if playing
	ApplyVolume(State);

	OnLayerVolumeChanged.Broadcast(Layer, ClampedVolume);

	UE_LOG(LogUWEnvironment, Verbose, TEXT("BGMSubsystem: Layer '%s' volume set to %.2f"), *Layer.ToString(), ClampedVolume);
}

void UUWBGMSubsystem::SetMasterVolume(float Volume)
{
	MasterVolume = FMath::Clamp(Volume, 0.0f, 1.0f);

	// Update all active layers
	for (auto& Pair : Layers)
	{
		ApplyVolume(Pair.Value);
	}

	UE_LOG(LogUWEnvironment, Verbose, TEXT("BGMSubsystem: Master volume set to %.2f"), MasterVolume);
}

// ========== Pause/Resume ==========

void UUWBGMSubsystem::PauseLayer(FGameplayTag Layer)
{
	FUWBGMLayerState* State = Layers.Find(Layer);
	if (!State)
	{
		return;
	}

	if (State->AudioComponent && State->AudioComponent->IsPlaying())
	{
		State->AudioComponent->SetPaused(true);
	}
	State->bIsPaused = true;

	UE_LOG(LogUWEnvironment, Verbose, TEXT("BGMSubsystem: Layer '%s' paused"), *Layer.ToString());
}

void UUWBGMSubsystem::ResumeLayer(FGameplayTag Layer)
{
	FUWBGMLayerState* State = Layers.Find(Layer);
	if (!State)
	{
		return;
	}

	if (State->AudioComponent && State->bIsPaused)
	{
		State->AudioComponent->SetPaused(false);
	}
	State->bIsPaused = false;

	UE_LOG(LogUWEnvironment, Verbose, TEXT("BGMSubsystem: Layer '%s' resumed"), *Layer.ToString());
}

void UUWBGMSubsystem::PauseAll()
{
	for (auto& Pair : Layers)
	{
		PauseLayer(Pair.Key);
	}
}

void UUWBGMSubsystem::ResumeAll()
{
	for (auto& Pair : Layers)
	{
		ResumeLayer(Pair.Key);
	}
}

// ========== Queries ==========

const UUWBGMTrackData* UUWBGMSubsystem::GetActiveTrack(FGameplayTag Layer) const
{
	const FUWBGMLayerState* State = Layers.Find(Layer);
	if (!State)
	{
		return nullptr;
	}
	return State->ActiveTrackData;
}

bool UUWBGMSubsystem::IsLayerPlaying(FGameplayTag Layer) const
{
	const FUWBGMLayerState* State = Layers.Find(Layer);
	if (!State || !State->AudioComponent)
	{
		return false;
	}
	return State->AudioComponent->IsPlaying() && !State->bIsPaused;
}

bool UUWBGMSubsystem::IsAnyPlaying() const
{
	for (const auto& Pair : Layers)
	{
		const FUWBGMLayerState& State = Pair.Value;
		if (State.AudioComponent && State.AudioComponent->IsPlaying() && !State.bIsPaused)
		{
			return true;
		}
	}
	return false;
}

float UUWBGMSubsystem::GetEffectiveVolume(FGameplayTag Layer) const
{
	const FUWBGMLayerState* State = Layers.Find(Layer);
	if (!State || !State->ActiveTrackData)
	{
		return 0.0f;
	}
	return State->ActiveTrackData->Volume * State->LayerVolume * MasterVolume;
}

// ========== Private Helpers ==========

UAudioComponent* UUWBGMSubsystem::CreateAudioComponent()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// Create the audio component attached to the world's game instance or first player controller
	// For BGM we use a non-spatialized component on a persistent object
	UAudioComponent* Comp = NewObject<UAudioComponent>(World->GetWorldSettings());
	if (Comp)
	{
		Comp->RegisterComponentWithWorld(World);
		Comp->bAutoActivate = false;
		Comp->bAutoDestroy = false;
	}
	return Comp;
}

void UUWBGMSubsystem::ApplyVolume(FUWBGMLayerState& LayerState)
{
	if (!LayerState.AudioComponent || !LayerState.ActiveTrackData)
	{
		return;
	}

	// Don't override volume during an active crossfade — Tick handles that
	if (LayerState.bIsCrossfading)
	{
		return;
	}

	const float EffectiveVol = LayerState.ActiveTrackData->Volume * LayerState.LayerVolume * MasterVolume;
	LayerState.AudioComponent->SetVolumeMultiplier(EffectiveVol);
}

void UUWBGMSubsystem::CleanupAudioComponent(UAudioComponent* Component)
{
	if (!Component)
	{
		return;
	}
	Component->Stop();
	Component->DestroyComponent();
}

float UUWBGMSubsystem::ResolveCrossfadeTime(float RequestedTime, const UUWBGMTrackData* TrackData) const
{
	if (RequestedTime >= 0.0f)
	{
		return RequestedTime;
	}

	if (TrackData && TrackData->FadeInDuration > 0.0f)
	{
		return TrackData->FadeInDuration;
	}

	return DefaultCrossfadeDuration;
}
