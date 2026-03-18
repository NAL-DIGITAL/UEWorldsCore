// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWMusicPlayer.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UAudioComponent;

UENUM(BlueprintType)
enum class EUWMusicPlaybackMode : uint8
{
	/** Play a single track then stop */
	Single,
	/** Loop the current track */
	Loop,
	/** Shuffle tracks randomly */
	Shuffle,
	/** Play tracks sequentially, looping back to start */
	Sequential
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWMusicPlayerTrackChangedDelegate, int32, NewIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWMusicPlayerPlaybackStartedDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWMusicPlayerPlaybackStoppedDelegate);

/**
 * UWMusicPlayer - World-placed music source with playlist support.
 * Inherits AUWPrimitive so it can be controlled via the signal system
 * (e.g., a switch sending "Play" or "Stop" signals).
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWMusicPlayer : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWMusicPlayer();

	// ========== Components ==========

	/** Visual mesh for the music player */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PlayerMesh;

	/** Audio component for playback */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UAudioComponent> AudioComponent;

	/** Range sphere for spatialized audio falloff visualization */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> RangeVolume;

	// ========== Settings ==========

	/** List of tracks to play */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicPlayer|Settings")
	TArray<TObjectPtr<USoundBase>> Playlist;

	/** How tracks advance */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicPlayer|Settings")
	EUWMusicPlaybackMode PlaybackMode = EUWMusicPlaybackMode::Sequential;

	/** Master volume (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicPlayer|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Volume = 0.8f;

	/** Whether to start playing on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicPlayer|Settings")
	bool bAutoPlay = false;

	/** Whether audio is spatialized (3D) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicPlayer|Settings")
	bool bSpatialize = true;

	/** Attenuation radius for spatialized audio */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicPlayer|Settings", meta = (ClampMin = "100.0", EditCondition = "bSpatialize"))
	float AttenuationRadius = 1500.0f;

	/** Fade-in time in seconds when starting playback */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicPlayer|Settings", meta = (ClampMin = "0.0"))
	float FadeInTime = 1.0f;

	/** Fade-out time in seconds when stopping playback */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW MusicPlayer|Settings", meta = (ClampMin = "0.0"))
	float FadeOutTime = 1.0f;

	// ========== State ==========

	/** Whether the player is currently playing */
	UPROPERTY(BlueprintReadOnly, Category = "UW MusicPlayer|State", ReplicatedUsing = OnRep_IsPlaying)
	bool bIsPlaying = false;

	/** Index of the current track in the playlist */
	UPROPERTY(BlueprintReadOnly, Category = "UW MusicPlayer|State", ReplicatedUsing = OnRep_CurrentTrackIndex)
	int32 CurrentTrackIndex = 0;

	// ========== Functions ==========

	/** Start playback from the current track */
	UFUNCTION(BlueprintCallable, Category = "UW MusicPlayer|Control")
	void Play();

	/** Stop playback with fade-out */
	UFUNCTION(BlueprintCallable, Category = "UW MusicPlayer|Control")
	void Stop();

	/** Pause playback (preserves position) */
	UFUNCTION(BlueprintCallable, Category = "UW MusicPlayer|Control")
	void Pause();

	/** Resume playback from paused state */
	UFUNCTION(BlueprintCallable, Category = "UW MusicPlayer|Control")
	void Resume();

	/** Advance to the next track */
	UFUNCTION(BlueprintCallable, Category = "UW MusicPlayer|Control")
	void NextTrack();

	/** Go back to the previous track */
	UFUNCTION(BlueprintCallable, Category = "UW MusicPlayer|Control")
	void PreviousTrack();

	/** Set the master volume (0-1) */
	UFUNCTION(BlueprintCallable, Category = "UW MusicPlayer|Control")
	void SetVolume(float NewVolume);

	/** Set the playback mode */
	UFUNCTION(BlueprintCallable, Category = "UW MusicPlayer|Control")
	void SetPlaybackMode(EUWMusicPlaybackMode NewMode);

	/** Get the currently playing sound */
	UFUNCTION(BlueprintPure, Category = "UW MusicPlayer|Query")
	USoundBase* GetCurrentTrack() const;

	/** Is the player currently playing? */
	UFUNCTION(BlueprintPure, Category = "UW MusicPlayer|Query")
	bool IsPlaying() const { return bIsPlaying; }

	// ========== Events ==========

	/** Fired when the track changes */
	UPROPERTY(BlueprintAssignable, Category = "UW MusicPlayer|Events")
	FUWMusicPlayerTrackChangedDelegate OnTrackChanged;

	/** Fired when playback starts */
	UPROPERTY(BlueprintAssignable, Category = "UW MusicPlayer|Events")
	FUWMusicPlayerPlaybackStartedDelegate OnPlaybackStarted;

	/** Fired when playback stops */
	UPROPERTY(BlueprintAssignable, Category = "UW MusicPlayer|Events")
	FUWMusicPlayerPlaybackStoppedDelegate OnPlaybackStopped;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW MusicPlayer|Events", meta = (DisplayName = "On Track Changed"))
	void K2_OnTrackChanged(int32 NewIndex);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW MusicPlayer|Events", meta = (DisplayName = "On Playback Started"))
	void K2_OnPlaybackStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW MusicPlayer|Events", meta = (DisplayName = "On Playback Stopped"))
	void K2_OnPlaybackStopped();

	UFUNCTION()
	void OnRep_IsPlaying();

	UFUNCTION()
	void OnRep_CurrentTrackIndex();

private:
	/** Whether the player is paused (distinct from stopped) */
	bool bIsPaused = false;

	/** Timer handle for fade-out completion */
	FTimerHandle FadeOutTimerHandle;

	/** Callback when the audio component finishes playing */
	UFUNCTION()
	void OnAudioFinished();

	/** Apply current sound to the audio component and start playing */
	void PlayCurrentTrack();

	/** Advance to the next track index based on playback mode */
	int32 GetNextTrackIndex() const;

	/** Configure attenuation settings on the audio component */
	void ConfigureAttenuation();
};
