// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UWBeatMap.generated.h"

/**
 * Type of note in a rhythm game beat map.
 */
UENUM(BlueprintType)
enum class EUWNoteType : uint8
{
	/** Single press */
	Tap,
	/** Press and hold for duration */
	Hold,
	/** Directional input */
	Swipe,
	/** Multiple simultaneous inputs */
	Multi
};

/**
 * A single note in a beat map — describes when, where, and what type of input is expected.
 */
USTRUCT(BlueprintType)
struct UWOBJECTS_API FUWBeatNote
{
	GENERATED_BODY()

	/** Time in seconds from song start when this note should be hit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BeatMap")
	float TimeStamp = 0.f;

	/** Lane/column index (0-based) this note appears in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BeatMap", meta = (ClampMin = "0"))
	int32 Lane = 0;

	/** The type of input required */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BeatMap")
	EUWNoteType NoteType = EUWNoteType::Tap;

	/** Duration in seconds — only meaningful for Hold notes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BeatMap", meta = (ClampMin = "0.0", EditCondition = "NoteType == EUWNoteType::Hold"))
	float Duration = 0.f;

	/** Direction for Swipe notes: 0=Up, 1=Right, 2=Down, 3=Left */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BeatMap", meta = (ClampMin = "0", ClampMax = "3", EditCondition = "NoteType == EUWNoteType::Swipe"))
	int32 Direction = 0;
};

/**
 * UWBeatMap - Data asset defining a rhythm game song chart.
 *
 * Contains song metadata (title, artist, BPM, difficulty) and an array of
 * FUWBeatNote entries that describe every note the player must hit. Each note
 * has a timestamp, lane, type, and optional duration/direction.
 *
 * Used by AUWNoteSpawner to schedule note actor spawning during playback.
 */
UCLASS(BlueprintType)
class UWOBJECTS_API UUWBeatMap : public UDataAsset
{
	GENERATED_BODY()

public:
	// ========== Song Metadata ==========

	/** Title of the song */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BeatMap|Metadata")
	FString SongTitle;

	/** Artist or composer */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BeatMap|Metadata")
	FString Artist;

	/** Beats per minute — used for visual snapping and spawner timing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BeatMap|Metadata", meta = (ClampMin = "1.0", ClampMax = "400.0"))
	float BPM = 120.f;

	/** The music sound wave to play during this beat map */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BeatMap|Metadata")
	TObjectPtr<USoundWave> Music = nullptr;

	// ========== Chart Configuration ==========

	/** Number of lanes (columns) in the chart. Typical values: 4, 5, 6, 8 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BeatMap|Chart", meta = (ClampMin = "1", ClampMax = "16"))
	int32 LaneCount = 4;

	/** Difficulty rating (1-10). For display/filtering only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BeatMap|Chart", meta = (ClampMin = "1", ClampMax = "10"))
	int32 Difficulty = 1;

	/** All notes in this beat map. Should be sorted by TimeStamp for efficient spawning. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW BeatMap|Chart")
	TArray<FUWBeatNote> Notes;

	// ========== Helpers ==========

	/** Sort all notes by their TimeStamp (ascending). Call after editing notes. */
	UFUNCTION(BlueprintCallable, Category = "UW BeatMap")
	void SortNotes();

	/** Get the total duration of this beat map (timestamp of last note + its duration) */
	UFUNCTION(BlueprintPure, Category = "UW BeatMap")
	float GetDuration() const;

	/** Get all notes whose TimeStamp falls within [StartTime, EndTime].
	 *  Assumes Notes are sorted — uses binary search for efficiency. */
	UFUNCTION(BlueprintCallable, Category = "UW BeatMap")
	TArray<FUWBeatNote> GetNotesInRange(float StartTime, float EndTime) const;

	/** Get total note count */
	UFUNCTION(BlueprintPure, Category = "UW BeatMap")
	int32 GetNoteCount() const { return Notes.Num(); }
};
