// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWTimingJudgeComponent.h"
#include "UWObjects.h"

UUWTimingJudgeComponent::UUWTimingJudgeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickInterval = 0.0f;
}

void UUWTimingJudgeComponent::BeginPlay()
{
	Super::BeginPlay();

	ResetStats();
}

void UUWTimingJudgeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Auto-process missed notes based on world time.
	// We need a reference time — use the NoteSpawner's playback position.
	// The component owner should pass the current playback time via ProcessMissedNotes().
	// As a fallback, we process based on the oldest unresolved note's time + BadWindow.
	// This is handled in ProcessMissedNotes when called externally.
}

// ==========================================================================
// Note Registration
// ==========================================================================

void UUWTimingJudgeComponent::RegisterExpectedNote(float ExpectedTime, int32 Lane, EUWNoteType NoteType)
{
	FUWExpectedNote NewNote;
	NewNote.ExpectedTime = ExpectedTime;
	NewNote.Lane = Lane;
	NewNote.NoteType = NoteType;
	NewNote.bJudged = false;

	// Insert in sorted order by ExpectedTime
	int32 InsertIndex = ExpectedNotes.Num();
	for (int32 i = ExpectedNotes.Num() - 1; i >= 0; --i)
	{
		if (ExpectedNotes[i].ExpectedTime <= ExpectedTime)
		{
			InsertIndex = i + 1;
			break;
		}
		InsertIndex = i;
	}
	ExpectedNotes.Insert(NewNote, InsertIndex);
	++TotalRegistered;
}

// ==========================================================================
// Judgement
// ==========================================================================

EUWTimingGrade UUWTimingJudgeComponent::JudgeInput(float InputTime, int32 Lane)
{
	// Find the closest unjudged note in the specified lane within the BadWindow
	int32 BestIndex = INDEX_NONE;
	float BestOffset = BadWindow + 1.0f; // Start beyond worst window

	for (int32 i = 0; i < ExpectedNotes.Num(); ++i)
	{
		FUWExpectedNote& Note = ExpectedNotes[i];

		if (Note.bJudged)
		{
			continue;
		}

		if (Note.Lane != Lane)
		{
			continue;
		}

		const float Offset = FMath::Abs(InputTime - Note.ExpectedTime);

		// Skip notes that are too far in the future (not yet in range)
		if (InputTime < Note.ExpectedTime - BadWindow)
		{
			// Notes are sorted — all remaining notes are further in the future
			break;
		}

		// Skip notes that are too far in the past
		if (InputTime > Note.ExpectedTime + BadWindow)
		{
			continue;
		}

		if (Offset < BestOffset)
		{
			BestOffset = Offset;
			BestIndex = i;
		}
	}

	if (BestIndex == INDEX_NONE)
	{
		// No matching note found within any window — this is a phantom press, not a miss.
		// Don't penalize for pressing when no note is near.
		return EUWTimingGrade::Miss;
	}

	// Mark the note as judged
	ExpectedNotes[BestIndex].bJudged = true;

	// Determine grade
	const EUWTimingGrade Grade = GradeFromOffset(BestOffset);

	// Apply judgement (updates score, streak, fires delegates)
	ApplyJudgement(Grade);

	return Grade;
}

void UUWTimingJudgeComponent::ProcessMissedNotes(float CurrentTime)
{
	for (int32 i = EarliestUnjudgedIndex; i < ExpectedNotes.Num(); ++i)
	{
		FUWExpectedNote& Note = ExpectedNotes[i];

		if (Note.bJudged)
		{
			// Advance the earliest unjudged index past already-judged notes
			if (i == EarliestUnjudgedIndex)
			{
				++EarliestUnjudgedIndex;
			}
			continue;
		}

		// If the current time is past the note's deadline (ExpectedTime + BadWindow),
		// it's a miss
		if (CurrentTime > Note.ExpectedTime + BadWindow)
		{
			Note.bJudged = true;
			ApplyJudgement(EUWTimingGrade::Miss);

			if (i == EarliestUnjudgedIndex)
			{
				++EarliestUnjudgedIndex;
			}
		}
		else
		{
			// Notes are sorted — if this note isn't missed yet, neither are later ones
			break;
		}
	}
}

// ==========================================================================
// Score & Streak
// ==========================================================================

void UUWTimingJudgeComponent::ApplyJudgement(EUWTimingGrade Grade)
{
	// Update grade counters
	switch (Grade)
	{
	case EUWTimingGrade::Perfect: ++TotalPerfect; break;
	case EUWTimingGrade::Great:   ++TotalGreat;   break;
	case EUWTimingGrade::Good:    ++TotalGood;    break;
	case EUWTimingGrade::Bad:     ++TotalBad;     break;
	case EUWTimingGrade::Miss:    ++TotalMiss;    break;
	}

	// Update streak
	if (Grade != EUWTimingGrade::Miss)
	{
		++CurrentStreak;
		BestStreak = FMath::Max(BestStreak, CurrentStreak);
		UpdateMultiplier();
	}
	else
	{
		if (CurrentStreak > 0)
		{
			const int32 BrokenStreak = CurrentStreak;
			CurrentStreak = 0;
			ScoreMultiplier = 1.0f;

			OnStreakBroken.Broadcast(BrokenStreak);
			K2_OnStreakBroken(BrokenStreak);
		}
	}

	// Calculate score for this note
	const int32 BaseScoreVal = GetBaseScore(Grade);
	const int32 ScoreAwarded = FMath::RoundToInt32(BaseScoreVal * ScoreMultiplier);
	TotalScore += ScoreAwarded;

	// Fire delegates
	OnNoteJudged.Broadcast(Grade, ScoreAwarded, CurrentStreak);
	K2_OnNoteJudged(Grade, ScoreAwarded, CurrentStreak);

	// Check full combo
	CheckFullCombo();

	UE_LOG(LogUWObjects, Verbose, TEXT("TimingJudge: Grade=%d, Score=%d (x%.2f), Streak=%d, Total=%d"),
		static_cast<int32>(Grade), ScoreAwarded, ScoreMultiplier, CurrentStreak, TotalScore);
}

void UUWTimingJudgeComponent::UpdateMultiplier()
{
	if (StreakPerMultiplierStep <= 0)
	{
		ScoreMultiplier = 1.0f;
		return;
	}

	const float Steps = static_cast<float>(CurrentStreak / StreakPerMultiplierStep);
	ScoreMultiplier = FMath::Min(1.0f + Steps * 0.25f, MaxScoreMultiplier);
}

int32 UUWTimingJudgeComponent::GetBaseScore(EUWTimingGrade Grade) const
{
	switch (Grade)
	{
	case EUWTimingGrade::Perfect: return PerfectScore;
	case EUWTimingGrade::Great:   return GreatScore;
	case EUWTimingGrade::Good:    return GoodScore;
	case EUWTimingGrade::Bad:     return BadScore;
	case EUWTimingGrade::Miss:    return 0;
	default:                      return 0;
	}
}

EUWTimingGrade UUWTimingJudgeComponent::GradeFromOffset(float AbsOffset) const
{
	if (AbsOffset <= PerfectWindow)
	{
		return EUWTimingGrade::Perfect;
	}
	if (AbsOffset <= GreatWindow)
	{
		return EUWTimingGrade::Great;
	}
	if (AbsOffset <= GoodWindow)
	{
		return EUWTimingGrade::Good;
	}
	if (AbsOffset <= BadWindow)
	{
		return EUWTimingGrade::Bad;
	}
	return EUWTimingGrade::Miss;
}

void UUWTimingJudgeComponent::CheckFullCombo()
{
	if (bFullComboFired)
	{
		return;
	}

	// Full combo: all registered notes judged with zero misses
	const int32 Judged = GetTotalNotesJudged();
	if (Judged >= TotalRegistered && TotalRegistered > 0 && TotalMiss == 0)
	{
		bFullComboFired = true;
		OnFullCombo.Broadcast();
		K2_OnFullCombo();

		UE_LOG(LogUWObjects, Log, TEXT("TimingJudge: FULL COMBO! %d notes, Score=%d"), TotalRegistered, TotalScore);
	}
}

// ==========================================================================
// Queries
// ==========================================================================

float UUWTimingJudgeComponent::GetAccuracyPercentage() const
{
	const int32 Total = GetTotalNotesJudged();
	if (Total == 0)
	{
		return 0.0f;
	}

	// Weighted accuracy: Perfect=100%, Great=85%, Good=65%, Bad=40%, Miss=0%
	const float WeightedHits =
		TotalPerfect * 1.0f +
		TotalGreat * 0.85f +
		TotalGood * 0.65f +
		TotalBad * 0.40f;

	return (WeightedHits / static_cast<float>(Total)) * 100.0f;
}

int32 UUWTimingJudgeComponent::GetTotalNotesJudged() const
{
	return TotalPerfect + TotalGreat + TotalGood + TotalBad + TotalMiss;
}

FString UUWTimingJudgeComponent::GetLetterGrade() const
{
	const float Accuracy = GetAccuracyPercentage();

	if (Accuracy >= 95.0f) return TEXT("S");
	if (Accuracy >= 90.0f) return TEXT("A");
	if (Accuracy >= 80.0f) return TEXT("B");
	if (Accuracy >= 70.0f) return TEXT("C");
	if (Accuracy >= 60.0f) return TEXT("D");
	return TEXT("F");
}

// ==========================================================================
// Reset
// ==========================================================================

void UUWTimingJudgeComponent::ResetStats()
{
	CurrentStreak = 0;
	BestStreak = 0;
	TotalPerfect = 0;
	TotalGreat = 0;
	TotalGood = 0;
	TotalBad = 0;
	TotalMiss = 0;
	ScoreMultiplier = 1.0f;
	TotalScore = 0;
	TotalRegistered = 0;
	EarliestUnjudgedIndex = 0;
	bFullComboFired = false;

	ExpectedNotes.Empty();
}
