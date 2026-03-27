// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Objects/UWBeatMap.h"
#include "UWTimingJudgeComponent.generated.h"

/**
 * Timing grade for rhythm game note judgements.
 */
UENUM(BlueprintType)
enum class EUWTimingGrade : uint8
{
	/** Within the perfect window (tightest timing) */
	Perfect,
	/** Within the great window */
	Great,
	/** Within the good window */
	Good,
	/** Within the bad window (widest accepted timing) */
	Bad,
	/** Outside all windows or no input received */
	Miss
};

/**
 * Internal struct tracking an expected note arrival for the judge.
 */
USTRUCT()
struct FUWExpectedNote
{
	GENERATED_BODY()

	/** Time the note should be hit (in playback seconds) */
	float ExpectedTime = 0.f;

	/** Lane the note is in */
	int32 Lane = 0;

	/** Note type */
	EUWNoteType NoteType = EUWNoteType::Tap;

	/** Whether this note has already been judged */
	bool bJudged = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWNoteJudgedDelegate, EUWTimingGrade, Grade, int32, ScoreAwarded, int32, CurrentStreak);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWStreakBrokenDelegate, int32, FinalStreak);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWFullComboDelegate);

/**
 * UWTimingJudgeComponent - Evaluates player input timing against expected notes.
 *
 * Attach to the same actor as a UWNoteSpawner, or to any actor that needs to
 * judge rhythm game inputs. The NoteSpawner auto-detects this component and
 * registers expected notes. Player code calls JudgeInput() with the current
 * time and lane to get a timing grade.
 *
 * Scoring:
 *  - Perfect: 300 * multiplier
 *  - Great:   200 * multiplier
 *  - Good:    100 * multiplier
 *  - Bad:      50 * multiplier
 *  - Miss:      0 (resets multiplier)
 *
 * Multiplier increases with streak: 1.0x base, +0.25x every 10 consecutive hits,
 * capped at MaxScoreMultiplier.
 *
 * Notes past the BadWindow are auto-missed via ProcessMissedNotes(), which the
 * component calls each tick.
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent, DisplayName = "Timing Judge"))
class UWOBJECTS_API UUWTimingJudgeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWTimingJudgeComponent();

	// ========== Timing Windows (seconds, half-width) ==========

	/** Half-window for Perfect grade */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Windows", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	float PerfectWindow = 0.03f;

	/** Half-window for Great grade */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Windows", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	float GreatWindow = 0.06f;

	/** Half-window for Good grade */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Windows", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	float GoodWindow = 0.10f;

	/** Half-window for Bad grade. Notes outside this are missed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Windows", meta = (ClampMin = "0.01", ClampMax = "0.5"))
	float BadWindow = 0.15f;

	// ========== Scoring Configuration ==========

	/** Base score awarded for a Perfect hit (before multiplier) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Scoring", meta = (ClampMin = "0"))
	int32 PerfectScore = 300;

	/** Base score for Great */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Scoring", meta = (ClampMin = "0"))
	int32 GreatScore = 200;

	/** Base score for Good */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Scoring", meta = (ClampMin = "0"))
	int32 GoodScore = 100;

	/** Base score for Bad */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Scoring", meta = (ClampMin = "0"))
	int32 BadScore = 50;

	/** Maximum score multiplier (caps the streak bonus) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Scoring", meta = (ClampMin = "1.0"))
	float MaxScoreMultiplier = 4.0f;

	/** Number of consecutive hits before multiplier increases by 0.25 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW TimingJudge|Scoring", meta = (ClampMin = "1"))
	int32 StreakPerMultiplierStep = 10;

	// ========== State (Read-Only) ==========

	/** Current consecutive hit streak */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimingJudge|State")
	int32 CurrentStreak = 0;

	/** Best streak achieved this session */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimingJudge|State")
	int32 BestStreak = 0;

	/** Total Perfect judgements */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimingJudge|State")
	int32 TotalPerfect = 0;

	/** Total Great judgements */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimingJudge|State")
	int32 TotalGreat = 0;

	/** Total Good judgements */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimingJudge|State")
	int32 TotalGood = 0;

	/** Total Bad judgements */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimingJudge|State")
	int32 TotalBad = 0;

	/** Total Miss judgements */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimingJudge|State")
	int32 TotalMiss = 0;

	/** Current score multiplier */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimingJudge|State")
	float ScoreMultiplier = 1.0f;

	/** Accumulated total score */
	UPROPERTY(BlueprintReadOnly, Category = "UW TimingJudge|State")
	int32 TotalScore = 0;

	// ========== Core Functions ==========

	/** Register an expected note arrival. Called by UWNoteSpawner when a note is spawned. */
	UFUNCTION(BlueprintCallable, Category = "UW TimingJudge|Control")
	void RegisterExpectedNote(float ExpectedTime, int32 Lane, EUWNoteType NoteType);

	/** Judge a player input against the nearest expected note in the given lane.
	 *  Returns the timing grade. The score and streak are updated internally. */
	UFUNCTION(BlueprintCallable, Category = "UW TimingJudge|Control")
	EUWTimingGrade JudgeInput(float InputTime, int32 Lane);

	/** Auto-miss all expected notes whose window has fully elapsed.
	 *  Called automatically each tick, but can also be called manually. */
	UFUNCTION(BlueprintCallable, Category = "UW TimingJudge|Control")
	void ProcessMissedNotes(float CurrentTime);

	/** Reset all stats and clear expected notes for a new song */
	UFUNCTION(BlueprintCallable, Category = "UW TimingJudge|Control")
	void ResetStats();

	// ========== Queries ==========

	/** Get accuracy as a percentage (0-100). Returns 0 if no notes judged. */
	UFUNCTION(BlueprintPure, Category = "UW TimingJudge|Query")
	float GetAccuracyPercentage() const;

	/** Get total number of notes judged (including misses) */
	UFUNCTION(BlueprintPure, Category = "UW TimingJudge|Query")
	int32 GetTotalNotesJudged() const;

	/** Check if the player has achieved a full combo so far (zero misses) */
	UFUNCTION(BlueprintPure, Category = "UW TimingJudge|Query")
	bool IsFullCombo() const { return TotalMiss == 0 && GetTotalNotesJudged() > 0; }

	/** Get a letter grade based on accuracy: S (95+), A (90+), B (80+), C (70+), D (60+), F */
	UFUNCTION(BlueprintPure, Category = "UW TimingJudge|Query")
	FString GetLetterGrade() const;

	// ========== Events ==========

	/** Fired when a note is judged (hit or miss) */
	UPROPERTY(BlueprintAssignable, Category = "UW TimingJudge|Events")
	FUWNoteJudgedDelegate OnNoteJudged;

	/** Fired when a streak is broken by a miss */
	UPROPERTY(BlueprintAssignable, Category = "UW TimingJudge|Events")
	FUWStreakBrokenDelegate OnStreakBroken;

	/** Fired when all registered notes have been judged with zero misses */
	UPROPERTY(BlueprintAssignable, Category = "UW TimingJudge|Events")
	FUWFullComboDelegate OnFullCombo;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW TimingJudge|Events", meta = (DisplayName = "On Note Judged"))
	void K2_OnNoteJudged(EUWTimingGrade Grade, int32 ScoreAwarded, int32 Streak);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW TimingJudge|Events", meta = (DisplayName = "On Streak Broken"))
	void K2_OnStreakBroken(int32 FinalStreak);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW TimingJudge|Events", meta = (DisplayName = "On Full Combo"))
	void K2_OnFullCombo();

private:
	/** Queue of expected notes, ordered by ExpectedTime */
	TArray<FUWExpectedNote> ExpectedNotes;

	/** Index tracking the earliest unjudged note for ProcessMissedNotes */
	int32 EarliestUnjudgedIndex = 0;

	/** Whether we've already fired the full-combo event */
	bool bFullComboFired = false;

	/** Total notes that were registered (for full-combo check) */
	int32 TotalRegistered = 0;

	/** Apply a judgement: update score, streak, fire delegates */
	void ApplyJudgement(EUWTimingGrade Grade);

	/** Recalculate the score multiplier based on current streak */
	void UpdateMultiplier();

	/** Get the base score value for a given grade */
	int32 GetBaseScore(EUWTimingGrade Grade) const;

	/** Determine the timing grade from an absolute time offset */
	EUWTimingGrade GradeFromOffset(float AbsOffset) const;

	/** Check and fire full-combo event if conditions are met */
	void CheckFullCombo();
};
