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

	// Binary search for the first note with TimeStamp >= StartTime
	int32 Low = 0;
	int32 High = Notes.Num() - 1;
	int32 FirstIndex = Notes.Num(); // Default: no match

	while (Low <= High)
	{
		const int32 Mid = (Low + High) / 2;
		if (Notes[Mid].TimeStamp >= StartTime)
		{
			FirstIndex = Mid;
			High = Mid - 1;
		}
		else
		{
			Low = Mid + 1;
		}
	}

	// Collect all notes from FirstIndex up to EndTime
	for (int32 i = FirstIndex; i < Notes.Num(); ++i)
	{
		if (Notes[i].TimeStamp > EndTime)
		{
			break;
		}
		Result.Add(Notes[i]);
	}

	return Result;
}
