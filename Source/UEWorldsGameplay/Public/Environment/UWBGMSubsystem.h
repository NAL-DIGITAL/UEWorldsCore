// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWBGMSubsystem.generated.h"

class UAudioComponent;
class USoundBase;

// ========== Data Asset ==========

/**
 * UWBGMTrackData - Primary data asset defining a single background music track.
 * Designers create instances to configure music for different gameplay contexts.
 */
UCLASS(BlueprintType)
class UEWORLDSGAMEPLAY_API UUWBGMTrackData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Unique identifier for this track */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW BGM|Identity")
	FName TrackID;

	/** Localized display name */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW BGM|Identity")
	FText DisplayName;

	/** Sound asset to play */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW BGM|Audio")
	TSoftObjectPtr<USoundBase> Track;

	/** Gameplay context tag (e.g. UW.BGM.Combat, UW.BGM.Exploration) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW BGM|Audio")
	FGameplayTag Context;

	/** Layer this track belongs to (e.g. UW.BGM.Layer.Ambient, UW.BGM.Layer.Gameplay) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW BGM|Audio")
	FGameplayTag Layer;

	/** Base volume multiplier (0-1) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW BGM|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Volume = 1.0f;

	/** Whether the track should loop */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW BGM|Audio")
	bool bLoop = true;

	/** Duration of fade-in when this track starts playing (seconds) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW BGM|Audio", meta = (ClampMin = "0.0"))
	float FadeInDuration = 1.0f;

	/** Priority within its layer; higher priority tracks override lower ones */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW BGM|Audio", meta = (ClampMin = "0"))
	int32 Priority = 0;

	// ========== UPrimaryDataAsset Interface ==========

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId("UWBGMTrack", TrackID);
	}
};

// ========== Layer State ==========

/**
 * Runtime state for a single BGM layer (ambient, gameplay, cinematic, etc.)
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWBGMLayerState
{
	GENERATED_BODY()

	/** Currently playing track data on this layer */
	UPROPERTY(BlueprintReadOnly, Category = "UW BGM|Layer")
	TObjectPtr<const UUWBGMTrackData> ActiveTrackData = nullptr;

	/** Audio component driving playback on this layer */
	UPROPERTY(BlueprintReadOnly, Category = "UW BGM|Layer")
	TObjectPtr<UAudioComponent> AudioComponent = nullptr;

	/** Current volume multiplier for this layer (0-1) */
	UPROPERTY(BlueprintReadOnly, Category = "UW BGM|Layer")
	float LayerVolume = 1.0f;

	/** Whether this layer is paused */
	UPROPERTY(BlueprintReadOnly, Category = "UW BGM|Layer")
	bool bIsPaused = false;

	/** Whether a crossfade is in progress on this layer */
	bool bIsCrossfading = false;

	/** Audio component being faded out during a crossfade */
	TObjectPtr<UAudioComponent> FadingOutComponent = nullptr;

	/** Remaining crossfade time */
	float CrossfadeTimeRemaining = 0.0f;

	/** Total crossfade duration for current transition */
	float CrossfadeTimeTotal = 0.0f;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWBGMTrackChangedDelegate, FGameplayTag, Layer, const UUWBGMTrackData*, OldTrack, const UUWBGMTrackData* , NewTrack);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWBGMLayerVolumeChangedDelegate, FGameplayTag, Layer, float, NewVolume);

// ========== Subsystem ==========

/**
 * UWBGMSubsystem - World subsystem managing background music layers.
 * Supports gameplay-tag-based track selection, crossfading, multi-layer playback,
 * and per-layer volume control. Each layer (ambient, gameplay, cinematic) can play
 * one track independently with priority-based override.
 *
 * Not replicated; BGM is a client-local concern driven by gameplay state.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWBGMSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== UTickableWorldSubsystem ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ========== Configuration ==========

	/** Default crossfade duration in seconds when not specified per-call */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|BGM", meta = (ClampMin = "0.0"))
	float DefaultCrossfadeDuration = 2.0f;

	/** Global BGM volume multiplier applied to all layers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Environment|BGM", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MasterVolume = 1.0f;

	// ========== State ==========

	/** All active layer states, keyed by layer tag */
	UPROPERTY(BlueprintReadOnly, Category = "UW Environment|BGM")
	TMap<FGameplayTag, FUWBGMLayerState> Layers;

	// ========== Functions ==========

	/**
	 * Play a BGM track. The track's Layer tag determines which layer it plays on.
	 * If a track is already playing on that layer, it will be crossfaded out.
	 * @param TrackData      The track data asset to play.
	 * @param CrossfadeTime  Override crossfade duration (-1 = use track's FadeInDuration or default).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void PlayTrack(const UUWBGMTrackData* TrackData, float CrossfadeTime = -1.0f);

	/**
	 * Stop the track on a specific layer, fading it out.
	 * @param Layer      The layer tag to stop (e.g. UW.BGM.Layer.Gameplay).
	 * @param FadeOutTime  Duration of fade-out (-1 = use default crossfade duration).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void StopLayer(FGameplayTag Layer, float FadeOutTime = -1.0f);

	/** Stop all layers, fading them out */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void StopAll(float FadeOutTime = -1.0f);

	/**
	 * Crossfade from the current track on a layer to a new track.
	 * @param TrackData      The new track data asset.
	 * @param CrossfadeTime  Duration of the crossfade (-1 = use default).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void CrossfadeTo(const UUWBGMTrackData* TrackData, float CrossfadeTime = -1.0f);

	/**
	 * Set volume for a specific layer.
	 * @param Layer   Layer tag.
	 * @param Volume  Volume multiplier (0-1).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void SetLayerVolume(FGameplayTag Layer, float Volume);

	/** Set the master volume multiplier */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void SetMasterVolume(float Volume);

	/** Pause a specific layer */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void PauseLayer(FGameplayTag Layer);

	/** Resume a specific layer */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void ResumeLayer(FGameplayTag Layer);

	/** Pause all layers */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void PauseAll();

	/** Resume all layers */
	UFUNCTION(BlueprintCallable, Category = "UW Environment|BGM")
	void ResumeAll();

	/** Get the currently playing track data on a layer (nullptr if none) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|BGM")
	const UUWBGMTrackData* GetActiveTrack(FGameplayTag Layer) const;

	/** Check if a specific layer is currently playing */
	UFUNCTION(BlueprintPure, Category = "UW Environment|BGM")
	bool IsLayerPlaying(FGameplayTag Layer) const;

	/** Check if any layer is currently playing */
	UFUNCTION(BlueprintPure, Category = "UW Environment|BGM")
	bool IsAnyPlaying() const;

	/** Get the effective volume for a layer (LayerVolume * TrackVolume * MasterVolume) */
	UFUNCTION(BlueprintPure, Category = "UW Environment|BGM")
	float GetEffectiveVolume(FGameplayTag Layer) const;

	// ========== Events ==========

	/** Fired when the active track changes on any layer */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|BGM|Events")
	FUWBGMTrackChangedDelegate OnTrackChanged;

	/** Fired when a layer's volume changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Environment|BGM|Events")
	FUWBGMLayerVolumeChangedDelegate OnLayerVolumeChanged;

private:
	/** Create or retrieve an audio component for a given layer */
	UAudioComponent* CreateAudioComponent();

	/** Apply effective volume to an audio component based on its layer state and track data */
	void ApplyVolume(FUWBGMLayerState& LayerState);

	/** Cleanup a finished fading-out audio component */
	void CleanupAudioComponent(UAudioComponent* Component);

	/** Resolve the crossfade duration from the call parameter, track data, or default */
	float ResolveCrossfadeTime(float RequestedTime, const UUWBGMTrackData* TrackData) const;
};
