// Copyright NALWorlds Team. All Rights Reserved.

#include "Animation/UWMotionStyleDatabase.h"
#include "Animation/UWAnimationStyleComponent.h"
#include "UWAnimationModule.h"
#include "TimerManager.h"

// ─────────────────────────────────────────────────────────────
// UUWMotionStyleDatabase
// ─────────────────────────────────────────────────────────────

float UUWMotionStyleDatabase::ComputeStyleDistance(const FUWAnimationStyleParams& A, const FUWAnimationStyleParams& B)
{
	const float DE = A.Energy       - B.Energy;
	const float DO_ = A.Openness    - B.Openness;
	const float DT = A.Tension      - B.Tension;
	const float DI = A.Irregularity - B.Irregularity;
	const float DW = A.Weight       - B.Weight;
	return FMath::Sqrt(DE * DE + DO_ * DO_ + DT * DT + DI * DI + DW * DW);
}

UObject* UUWMotionStyleDatabase::FindBestDatabase(const FUWAnimationStyleParams& CurrentStyle) const
{
	const FUWMotionStyleEntry* BestEntry = nullptr;
	float BestDistance = TNumericLimits<float>::Max();

	for (const FUWMotionStyleEntry& Entry : Entries)
	{
		const float Distance = ComputeStyleDistance(CurrentStyle, Entry.StyleCenter);
		if (Distance > Entry.MatchRadius)
		{
			continue;
		}

		// Higher priority wins; on equal priority, shorter distance wins
		if (!BestEntry
			|| Entry.Priority > BestEntry->Priority
			|| (Entry.Priority == BestEntry->Priority && Distance < BestDistance))
		{
			BestEntry = &Entry;
			BestDistance = Distance;
		}
	}

	if (BestEntry)
	{
		return BestEntry->PoseSearchDatabase.Get();
	}

	// Fallback to default
	return DefaultEntry.PoseSearchDatabase.Get();
}

TArray<FUWMotionStyleBlend> UUWMotionStyleDatabase::FindBlendDatabases(
	const FUWAnimationStyleParams& CurrentStyle,
	int32 MaxResults) const
{
	MaxResults = FMath::Max(MaxResults, 1);

	// Collect all entries with their distances (no radius filter for blending)
	struct FCandidate
	{
		const FUWMotionStyleEntry* Entry;
		float Distance;
	};

	TArray<FCandidate> Candidates;
	Candidates.Reserve(Entries.Num());

	for (const FUWMotionStyleEntry& Entry : Entries)
	{
		if (Entry.PoseSearchDatabase.IsNull())
		{
			continue;
		}
		const float Distance = ComputeStyleDistance(CurrentStyle, Entry.StyleCenter);
		Candidates.Add({ &Entry, Distance });
	}

	// Sort by ascending distance
	Candidates.Sort([](const FCandidate& A, const FCandidate& B)
	{
		return A.Distance < B.Distance;
	});

	// Cap to MaxResults
	if (Candidates.Num() > MaxResults)
	{
		Candidates.SetNum(MaxResults);
	}

	// If no candidates at all, return default with weight 1
	if (Candidates.Num() == 0)
	{
		FUWMotionStyleBlend Fallback;
		Fallback.PoseSearchDatabase = DefaultEntry.PoseSearchDatabase;
		Fallback.BlendWeight = 1.0f;
		Fallback.StyleTag = DefaultEntry.StyleTag;
		return { Fallback };
	}

	// Check for an exact (or near-exact) match — give it full weight
	constexpr float ExactThreshold = KINDA_SMALL_NUMBER;
	if (Candidates[0].Distance <= ExactThreshold)
	{
		FUWMotionStyleBlend Result;
		Result.PoseSearchDatabase = Candidates[0].Entry->PoseSearchDatabase;
		Result.BlendWeight = 1.0f;
		Result.StyleTag = Candidates[0].Entry->StyleTag;
		return { Result };
	}

	// Compute inverse-distance weights
	float WeightSum = 0.0f;
	TArray<float> Weights;
	Weights.Reserve(Candidates.Num());

	for (const FCandidate& C : Candidates)
	{
		// Inverse distance — safe because we excluded exact matches above
		const float W = 1.0f / C.Distance;
		Weights.Add(W);
		WeightSum += W;
	}

	// Normalise and build result
	TArray<FUWMotionStyleBlend> Results;
	Results.Reserve(Candidates.Num());

	for (int32 Idx = 0; Idx < Candidates.Num(); ++Idx)
	{
		FUWMotionStyleBlend Blend;
		Blend.PoseSearchDatabase = Candidates[Idx].Entry->PoseSearchDatabase;
		Blend.BlendWeight = Weights[Idx] / WeightSum;
		Blend.StyleTag = Candidates[Idx].Entry->StyleTag;
		Results.Add(Blend);
	}

	return Results;
}

// ─────────────────────────────────────────────────────────────
// UUWMotionStyleComponent
// ─────────────────────────────────────────────────────────────

UUWMotionStyleComponent::UUWMotionStyleComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // We use a timer, not tick
	SetIsReplicatedByDefault(false);
}

void UUWMotionStyleComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		UE_LOG(LogUWAnimation, Warning, TEXT("UUWMotionStyleComponent: No owning actor."));
		return;
	}

	StyleComp = Owner->FindComponentByClass<UUWAnimationStyleComponent>();
	if (!StyleComp)
	{
		UE_LOG(LogUWAnimation, Warning,
			TEXT("UUWMotionStyleComponent on %s: No UUWAnimationStyleComponent found. Database selection will not function."),
			*Owner->GetName());
	}

	if (!StyleDatabase)
	{
		UE_LOG(LogUWAnimation, Warning,
			TEXT("UUWMotionStyleComponent on %s: No StyleDatabase assigned."),
			*Owner->GetName());
	}

	// Initial evaluation
	Evaluate();

	// Set up recurring timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			EvaluationTimerHandle,
			this,
			&UUWMotionStyleComponent::Evaluate,
			EvaluationInterval,
			/*bLoop=*/ true
		);
	}
}

void UUWMotionStyleComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EvaluationTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void UUWMotionStyleComponent::ForceEvaluate()
{
	Evaluate();

	// Reset the timer so the next scheduled evaluation is a full interval away
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EvaluationTimerHandle);
		World->GetTimerManager().SetTimer(
			EvaluationTimerHandle,
			this,
			&UUWMotionStyleComponent::Evaluate,
			EvaluationInterval,
			/*bLoop=*/ true
		);
	}
}

void UUWMotionStyleComponent::Evaluate()
{
	if (!StyleDatabase || !StyleComp)
	{
		return;
	}

	const FUWAnimationStyleParams& CurrentParams = StyleComp->CurrentStyle;

	// --- Single best database ---
	UObject* NewDatabase = StyleDatabase->FindBestDatabase(CurrentParams);

	// --- Blend set ---
	CachedBlendSet = StyleDatabase->FindBlendDatabases(CurrentParams);

	// Determine new style tag from the best blend entry (first element is closest)
	FGameplayTag NewStyleTag;
	if (CachedBlendSet.Num() > 0)
	{
		NewStyleTag = CachedBlendSet[0].StyleTag;
	}

	// Detect change
	if (NewDatabase != CurrentDatabase || NewStyleTag != CurrentStyleTag)
	{
		const FGameplayTag OldTag = CurrentStyleTag;
		UObject* OldDatabase = CurrentDatabase;

		CurrentDatabase = NewDatabase;
		CurrentStyleTag = NewStyleTag;

		UE_LOG(LogUWAnimation, Verbose,
			TEXT("UUWMotionStyleComponent on %s: Database changed [%s] -> [%s]"),
			*GetOwner()->GetName(),
			*OldTag.ToString(),
			*NewStyleTag.ToString());

		OnDatabaseChanged.Broadcast(OldTag, NewStyleTag, NewDatabase);
	}
}

UObject* UUWMotionStyleComponent::GetCurrentDatabase() const
{
	return CurrentDatabase;
}

TArray<FUWMotionStyleBlend> UUWMotionStyleComponent::GetBlendDatabases() const
{
	return CachedBlendSet;
}
