// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimeRewind/UWTimeRewindTypes.h"
#include "UWTimeRewindComponent.generated.h"

class UPrimitiveComponent;

// ========== Delegates ==========
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnRewindStarted, float, RewindDuration);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWOnRewindCompleted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnSnapshotCaptured, const FUWRewindSnapshot&, Snapshot);

/**
 * UWTimeRewindComponent — per-actor time recorder.
 *
 * Captures transform / velocity / health snapshots at FUWRewindConfig::SnapshotInterval,
 * stored in a circular history buffer of length FUWRewindConfig::HistoryDuration seconds.
 *
 * On StartRewind(Duration), the component disables physics and lerps the actor
 * backwards through stored snapshots over Duration seconds (scaled by RewindSpeed).
 * On StopRewind(), the actor is left at its current rewind state and physics restored.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWGAMEPLAY_API UUWTimeRewindComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWTimeRewindComponent();

	// ========== Config ==========

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind|Config")
	FUWRewindConfig Config;

	/** Start recording in BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind|Config")
	bool bAutoStartRecording = true;

	/** Visualize snapshot positions in editor / debug builds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind|Debug")
	bool bEnableDebugDraw = false;

	// ========== Public API ==========

	/** Begin capturing snapshots. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void StartRecording();

	/** Stop capturing snapshots (history is retained until rewind or component destruction). */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void StopRecording();

	/** Replay history backwards for Duration seconds (scaled by Config.RewindSpeed). */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void StartRewind(float Duration);

	/** Stop an in-progress rewind. Actor remains at its current rewound state. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void StopRewind();

	/** Clear the history buffer. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void ClearHistory();

	/** Apply a snapshot to the owning actor (transform, velocity, health). */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	void ApplySnapshot(const FUWRewindSnapshot& Snapshot);

	/** Capture the owning actor's current state into a snapshot (does NOT push to history). */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	FUWRewindSnapshot CaptureSnapshot() const;

	/** Linear interpolation between two snapshots. T=0 returns A, T=1 returns B. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	static FUWRewindSnapshot InterpolateSnapshot(float T, const FUWRewindSnapshot& A, const FUWRewindSnapshot& B);

	/** Read-only access to the most recent valid snapshot, or an empty one. */
	UFUNCTION(BlueprintCallable, Category = "UW TimeRewind")
	FUWRewindSnapshot GetLatestSnapshot() const;

	UFUNCTION(BlueprintPure, Category = "UW TimeRewind")
	bool IsRecording() const { return bIsRecording; }

	UFUNCTION(BlueprintPure, Category = "UW TimeRewind")
	bool IsRewinding() const { return bIsRewinding; }

	UFUNCTION(BlueprintPure, Category = "UW TimeRewind")
	int32 GetSnapshotCount() const { return NumValidSnapshots; }

	/** Returns the buffer capacity (max snapshots). */
	UFUNCTION(BlueprintPure, Category = "UW TimeRewind")
	int32 GetBufferCapacity() const { return SnapshotHistory.Num(); }

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW TimeRewind|Events")
	FUWOnRewindStarted OnRewindStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW TimeRewind|Events")
	FUWOnRewindCompleted OnRewindCompleted;

	UPROPERTY(BlueprintAssignable, Category = "UW TimeRewind|Events")
	FUWOnSnapshotCaptured OnSnapshotCaptured;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	// ─── Recording state ────────────────────────────────────────────────
	bool bIsRecording = false;
	float SnapshotAccumulator = 0.0f;

	/** Circular buffer of snapshots. Sized to ceil(HistoryDuration / SnapshotInterval). */
	UPROPERTY()
	TArray<FUWRewindSnapshot> SnapshotHistory;

	/** Next write slot in SnapshotHistory. */
	int32 WriteIndex = 0;

	/** Number of valid (filled) snapshots in the buffer (clamped to Num()). */
	int32 NumValidSnapshots = 0;

	// ─── Rewind state ───────────────────────────────────────────────────
	bool bIsRewinding = false;

	/** Number of seconds remaining in the active rewind. */
	float RewindRemaining = 0.0f;

	/** Total rewind duration when current rewind started (for delegate use). */
	float RewindTotalDuration = 0.0f;

	/** Snapshot we are rewinding TOWARD (most recent in time when rewind started). */
	int32 RewindFromIndex = INDEX_NONE;

	/** Cached physics state of root primitive (to restore after StopRewind). */
	UPROPERTY()
	TWeakObjectPtr<UPrimitiveComponent> CachedRootPrimitive;
	bool bWasSimulatingPhysics = false;
	bool bPhysicsStashed = false;

	// ─── Helpers ────────────────────────────────────────────────────────

	/** Recompute buffer size from Config and reset write state. */
	void RebuildBuffer();

	/** Push a snapshot into the ring buffer. */
	void PushSnapshot(const FUWRewindSnapshot& Snap);

	/** Returns the snapshot N steps back (0 = newest). nullptr if N out of range. */
	const FUWRewindSnapshot* PeekSnapshot(int32 StepsBack) const;

	/** Find the two snapshots straddling TargetTime; returns false if not in history. */
	bool FindStraddlingSnapshots(float TargetTime, FUWRewindSnapshot& OutNewer, FUWRewindSnapshot& OutOlder, float& OutAlpha) const;

	/** Pause physics on root primitive (cache initial state). */
	void StashPhysics();

	/** Restore previously-cached physics state. */
	void UnstashPhysics();

	/** Optional debug visualization. */
	void DrawDebug() const;
};
