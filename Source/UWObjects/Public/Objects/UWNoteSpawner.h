// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Objects/UWBeatMap.h"
#include "UWNoteSpawner.generated.h"

class UAudioComponent;
class UUWTimingJudgeComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWNoteSpawnedDelegate, AUWNoteSpawner*, Spawner, const FUWBeatNote&, Note);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSongCompleteDelegate, AUWNoteSpawner*, Spawner);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSongStartedDelegate, AUWNoteSpawner*, Spawner);

/**
 * UWNoteSpawner - Rhythm game note spawning primitive.
 *
 * Plays a UUWBeatMap and spawns note actors at timed intervals. Each note
 * is spawned TravelTime seconds before its intended hit time, giving it
 * time to travel from the spawn zone to the hit zone.
 *
 * The spawner sends "NoteSpawned" signals to all connected primitives each
 * time a note is spawned, and "SongComplete" when all notes have been
 * dispatched.
 *
 * Works with UUWTimingJudgeComponent: the spawner automatically registers
 * expected notes with any TimingJudge component on itself or on a connected
 * primitive.
 *
 * Signal integration:
 *  IN:  "Play" → StartPlayback, "Stop" → StopPlayback,
 *       "Pause" → PausePlayback, "Resume" → ResumePlayback
 *  OUT: "NoteSpawned" (lane in CustomFloats), "SongComplete"
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWNoteSpawner : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWNoteSpawner();

	// ========== Components ==========

	/** Audio component for music playback */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UAudioComponent> AudioComponent;

	// ========== Settings ==========

	/** The beat map data asset defining the song and note chart */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW NoteSpawner|Settings")
	TObjectPtr<UUWBeatMap> BeatMap;

	/** Time in seconds for a note to travel from spawn point to hit zone.
	 *  Notes are spawned this many seconds before their timestamp. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW NoteSpawner|Settings", meta = (ClampMin = "0.1", ClampMax = "10.0"))
	float TravelTime = 2.0f;

	/** Actor class to spawn for each note. Must be set for notes to appear.
	 *  The spawned actor receives lane/type info via tags and properties. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW NoteSpawner|Settings")
	TSubclassOf<AActor> NoteActorClass;

	/** Direction notes travel (world-space). Notes are spawned at the spawner's
	 *  location offset by -TravelDirection * TravelSpeed * TravelTime, and move
	 *  toward the spawner. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW NoteSpawner|Settings")
	FVector TravelDirection = FVector(-1.0f, 0.0f, 0.0f);

	/** Spacing between lanes in world units (perpendicular to TravelDirection) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW NoteSpawner|Settings", meta = (ClampMin = "10.0"))
	float LaneSpacing = 150.0f;

	/** Playback volume (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW NoteSpawner|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Volume = 1.0f;

	/** Whether to automatically start playback on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW NoteSpawner|Settings")
	bool bAutoPlay = false;

	/** Whether to loop the beat map when complete */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW NoteSpawner|Settings")
	bool bLoop = false;

	// ========== State (Replicated) ==========

	/** Current playback position in seconds */
	UPROPERTY(BlueprintReadOnly, Category = "UW NoteSpawner|State", Replicated)
	float PlaybackPosition = 0.f;

	/** Whether the spawner is currently playing */
	UPROPERTY(BlueprintReadOnly, Category = "UW NoteSpawner|State", ReplicatedUsing = OnRep_Playing)
	bool bPlaying = false;

	// ========== Playback Control ==========

	/** Begin playing the beat map: starts music and schedules note spawning */
	UFUNCTION(BlueprintCallable, Category = "UW NoteSpawner|Control")
	void StartPlayback();

	/** Stop playback completely and reset state */
	UFUNCTION(BlueprintCallable, Category = "UW NoteSpawner|Control")
	void StopPlayback();

	/** Pause playback (preserves position) */
	UFUNCTION(BlueprintCallable, Category = "UW NoteSpawner|Control")
	void PausePlayback();

	/** Resume playback from paused state */
	UFUNCTION(BlueprintCallable, Category = "UW NoteSpawner|Control")
	void ResumePlayback();

	// ========== Queries ==========

	/** Is the spawner currently playing? */
	UFUNCTION(BlueprintPure, Category = "UW NoteSpawner|Query")
	bool IsPlaying() const { return bPlaying; }

	/** Is the spawner paused? */
	UFUNCTION(BlueprintPure, Category = "UW NoteSpawner|Query")
	bool IsPaused() const { return bPaused; }

	/** Get current playback position in seconds */
	UFUNCTION(BlueprintPure, Category = "UW NoteSpawner|Query")
	float GetPlaybackPosition() const { return PlaybackPosition; }

	/** Get playback progress as 0-1 fraction */
	UFUNCTION(BlueprintPure, Category = "UW NoteSpawner|Query")
	float GetPlaybackProgress() const;

	/** Get the number of notes spawned so far */
	UFUNCTION(BlueprintPure, Category = "UW NoteSpawner|Query")
	int32 GetNotesSpawnedCount() const { return NextNoteIndex; }

	// ========== Events ==========

	/** Fired each time a note actor is spawned */
	UPROPERTY(BlueprintAssignable, Category = "UW NoteSpawner|Events")
	FUWNoteSpawnedDelegate OnNoteSpawned;

	/** Fired when all notes have been spawned (song chart complete) */
	UPROPERTY(BlueprintAssignable, Category = "UW NoteSpawner|Events")
	FUWSongCompleteDelegate OnSongComplete;

	/** Fired when playback starts */
	UPROPERTY(BlueprintAssignable, Category = "UW NoteSpawner|Events")
	FUWSongStartedDelegate OnSongStarted;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW NoteSpawner|Events", meta = (DisplayName = "On Note Spawned"))
	void K2_OnNoteSpawned(const FUWBeatNote& Note, AActor* NoteActor);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW NoteSpawner|Events", meta = (DisplayName = "On Song Complete"))
	void K2_OnSongComplete();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW NoteSpawner|Events", meta = (DisplayName = "On Song Started"))
	void K2_OnSongStarted();

	/** Blueprint-overridable: configure a freshly spawned note actor.
	 *  Default implementation sets velocity toward the hit zone. */
	UFUNCTION(BlueprintNativeEvent, Category = "UW NoteSpawner|Events", meta = (DisplayName = "Configure Note Actor"))
	void ConfigureNoteActor(AActor* NoteActor, const FUWBeatNote& Note);

	UFUNCTION()
	void OnRep_Playing();

private:
	/** Index of the next note to spawn from BeatMap->Notes */
	int32 NextNoteIndex = 0;

	/** Whether playback is paused */
	bool bPaused = false;

	/** Whether all notes have been spawned (waiting for song to finish) */
	bool bAllNotesSpawned = false;

	/** Cached timing judge component (on self or connected primitive) */
	UPROPERTY()
	TObjectPtr<UUWTimingJudgeComponent> CachedTimingJudge;

	/** Spawned note actors tracked for cleanup */
	TArray<TWeakObjectPtr<AActor>> SpawnedNoteActors;

	/** Spawn a single note actor and configure it */
	AActor* SpawnNoteActor(const FUWBeatNote& Note);

	/** Get the world-space spawn position for a note in a given lane */
	FVector GetNoteSpawnLocation(int32 Lane) const;

	/** Get the perpendicular axis to TravelDirection for lane offsets */
	FVector GetLaneAxis() const;

	/** Find and cache the timing judge component */
	void FindTimingJudge();

	/** Register a note with the timing judge (if available) */
	void RegisterNoteWithJudge(const FUWBeatNote& Note);

	/** Clean up destroyed note actors from the tracked array */
	void CleanupNoteActors();

	/** Callback when music finishes playing */
	UFUNCTION()
	void OnMusicFinished();
};
