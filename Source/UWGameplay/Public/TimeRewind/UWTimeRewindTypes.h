// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWTimeRewindTypes.generated.h"

/**
 * UWTimeRewindTypes — shared data for the Time Rewind subsystem.
 *
 * One snapshot is captured every SnapshotInterval seconds and stored in a
 * ring buffer of length ceil(HistoryDuration / SnapshotInterval).
 */

USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWRewindSnapshot
{
	GENERATED_BODY()

	/** World time at which the snapshot was captured. */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimeRewind")
	float Timestamp = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "UW TimeRewind")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "UW TimeRewind")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(BlueprintReadOnly, Category = "UW TimeRewind")
	FVector LinearVelocity = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "UW TimeRewind")
	FVector AngularVelocity = FVector::ZeroVector;

	/** Health (or any single scalar; unused if bRecordHealth=false). */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimeRewind")
	float Health = 0.0f;

	/** Free-form state flag names so callers can attach domain-specific tags. */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimeRewind")
	TArray<FName> StateFlags;

	/** Marks an uninitialized entry in the ring buffer. */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimeRewind")
	bool bValid = false;
};

/** Recording / rewind configuration applied per-component. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWRewindConfig
{
	GENERATED_BODY()

	/** How far back in time snapshots are retained (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind", meta = (ClampMin = "0.1"))
	float HistoryDuration = 5.0f;

	/** Time between snapshots (seconds). Smaller = smoother but more memory. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind", meta = (ClampMin = "0.01"))
	float SnapshotInterval = 0.05f;

	/** Capture and replay physics linear/angular velocity (and disable physics during rewind). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind")
	bool bRecordPhysics = true;

	/** Capture and replay Health (via UWHealthComponent or interface; fallback no-op if absent). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind")
	bool bRecordHealth = true;

	/** If true, rewind interpolates between snapshots; if false snaps cell-by-cell. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind")
	bool bSmoothRewindLerp = true;

	/** Multiplier on the rewind playback rate. 1.0 = real-time backwards, 2.0 = double speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimeRewind", meta = (ClampMin = "0.01"))
	float RewindSpeed = 1.0f;
};
