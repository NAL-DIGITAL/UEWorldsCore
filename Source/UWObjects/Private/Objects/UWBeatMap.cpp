// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWBeatMap.h"

void UUWBeatMap::SortNotes()
{
	Notes.Sort([](const FUWBeatNote& A, const FUWBeatNote& B)
	{
		return A.TimeStamp < B.TimeStamp;
	});
}

float UUWBeatMap::GetDuration() const
{
	if (Notes.Num() == 0)
	{
		return 0.f;
	}

	float MaxTime = 0.f;
	for (const FUWBeatNote& Note : Notes)
	{
		const float NoteEnd = Note.TimeStamp + Note.Duration;
		MaxTime = FMath::Max(MaxTime, NoteEnd);
	}
	return MaxTime;
}

TArray<FUWBeatNote> UUWBeatMap::GetNotesInRange(float StartTime, float EndTime) const
{
	TArray<FUWBeatNote> Result;

	if (Notes.Num() == 0 || StartTime > EndTime)
	{
		return Result;
	}

	// Notes are sorted by TimeStamp, but Hold/Sustain notes have a Duration that
	// extends past TimeStamp. A pure binary search on TimeStamp misses any hold
	// note that started *before* StartTime but is still active. Walk the whole
	// array (O(N)) to test the correct overlap predicate:
	//
	//   Note overlaps [StartTime, EndTime]  iff
	//     Note.TimeStamp + Note.Duration >= StartTime
	//     AND Note.TimeStamp <= EndTime
	for (const FUWBeatNote& Note : Notes)
	{
		const float NoteEnd = Note.TimeStamp + FMath::Max(0.f, Note.Duration);
		if (NoteEnd >= StartTime && Note.TimeStamp <= EndTime)
		{
			Result.Add(Note);
		}
	}

	return Result;
}
