// Copyright NALWorlds Team. All Rights Reserved.

#include "Progression/UWAchievementSubsystem.h"
#include "UWProgression.h"

void UUWAchievementSubsystem::RegisterAchievement(const FUWAchievement& Achievement)
{
	if (!Achievement.AchievementTag.IsValid())
	{
		UE_LOG(LogUWProgression, Warning, TEXT("UWAchievementSubsystem: Cannot register achievement with invalid tag"));
		return;
	}

	Definitions.Add(Achievement.AchievementTag, Achievement);

	// Initialize progress if not already tracked
	if (!ProgressMap.Contains(Achievement.AchievementTag))
	{
		FUWAchievementProgress Progress;
		Progress.AchievementTag = Achievement.AchievementTag;
		ProgressMap.Add(Achievement.AchievementTag, Progress);
	}

	// Build trigger → achievement reverse map
	if (Achievement.TriggerTag.IsValid())
	{
		TriggerToAchievementMap.Add(Achievement.TriggerTag, Achievement.AchievementTag);
	}

	UE_LOG(LogUWProgression, Log, TEXT("UWAchievementSubsystem: Registered achievement '%s' (%s, trigger=%s, count=%d)"),
		*Achievement.DisplayName.ToString(),
		*Achievement.AchievementTag.ToString(),
		*Achievement.TriggerTag.ToString(),
		Achievement.RequiredCount);
}

void UUWAchievementSubsystem::RegisterAchievements(const TArray<FUWAchievement>& Achievements)
{
	for (const FUWAchievement& Achievement : Achievements)
	{
		RegisterAchievement(Achievement);
	}
}

void UUWAchievementSubsystem::ReportProgress(FGameplayTag TriggerTag, int32 Delta)
{
	if (!TriggerTag.IsValid() || Delta <= 0)
	{
		return;
	}

	// Find all achievements triggered by this tag
	TArray<FGameplayTag> MatchingAchievements;
	TriggerToAchievementMap.MultiFind(TriggerTag, MatchingAchievements);

	for (const FGameplayTag& AchievementTag : MatchingAchievements)
	{
		FUWAchievementProgress* Progress = ProgressMap.Find(AchievementTag);
		if (!Progress || Progress->bCompleted)
		{
			continue;
		}

		Progress->CurrentCount += Delta;

		// Broadcast progress event
		if (const FUWAchievement* Def = Definitions.Find(AchievementTag))
		{
			OnAchievementProgress.Broadcast(*Def, Progress->CurrentCount, Def->RequiredCount);
		}

		CheckCompletion(AchievementTag);
	}
}

void UUWAchievementSubsystem::SetProgress(FGameplayTag AchievementTag, int32 NewCount)
{
	FUWAchievementProgress* Progress = ProgressMap.Find(AchievementTag);
	if (!Progress || Progress->bCompleted)
	{
		return;
	}

	Progress->CurrentCount = FMath::Max(0, NewCount);

	if (const FUWAchievement* Def = Definitions.Find(AchievementTag))
	{
		OnAchievementProgress.Broadcast(*Def, Progress->CurrentCount, Def->RequiredCount);
	}

	CheckCompletion(AchievementTag);
}

void UUWAchievementSubsystem::UnlockAchievement(FGameplayTag AchievementTag)
{
	FUWAchievementProgress* Progress = ProgressMap.Find(AchievementTag);
	if (!Progress || Progress->bCompleted)
	{
		return;
	}

	const FUWAchievement* Def = Definitions.Find(AchievementTag);
	if (!Def)
	{
		return;
	}

	Progress->CurrentCount = Def->RequiredCount;
	Progress->bCompleted = true;
	Progress->CompletedTime = GetWorld()->GetTimeSeconds();

	OnAchievementUnlocked.Broadcast(*Def, *Progress);

	UE_LOG(LogUWProgression, Log, TEXT("UWAchievementSubsystem: Achievement '%s' unlocked (force)"),
		*Def->DisplayName.ToString());
}

void UUWAchievementSubsystem::ResetProgress(FGameplayTag AchievementTag)
{
	FUWAchievementProgress* Progress = ProgressMap.Find(AchievementTag);
	if (Progress)
	{
		Progress->CurrentCount = 0;
		Progress->bCompleted = false;
		Progress->CompletedTime = 0.0f;
	}
}

void UUWAchievementSubsystem::ResetAll()
{
	for (auto& Pair : ProgressMap)
	{
		Pair.Value.CurrentCount = 0;
		Pair.Value.bCompleted = false;
		Pair.Value.CompletedTime = 0.0f;
	}
}

FUWAchievementProgress UUWAchievementSubsystem::GetProgress(FGameplayTag AchievementTag) const
{
	if (const FUWAchievementProgress* Progress = ProgressMap.Find(AchievementTag))
	{
		return *Progress;
	}
	return FUWAchievementProgress();
}

TArray<FUWAchievementProgress> UUWAchievementSubsystem::GetAllProgress() const
{
	TArray<FUWAchievementProgress> Result;
	ProgressMap.GenerateValueArray(Result);
	return Result;
}

TArray<FUWAchievement> UUWAchievementSubsystem::GetAllAchievements() const
{
	TArray<FUWAchievement> Result;
	Definitions.GenerateValueArray(Result);
	return Result;
}

float UUWAchievementSubsystem::GetCompletionPercent() const
{
	if (Definitions.Num() == 0)
	{
		return 0.0f;
	}

	int32 CompletedCount = 0;
	for (const auto& Pair : ProgressMap)
	{
		if (Pair.Value.bCompleted)
		{
			CompletedCount++;
		}
	}

	return static_cast<float>(CompletedCount) / static_cast<float>(Definitions.Num());
}

int32 UUWAchievementSubsystem::GetTotalPoints() const
{
	int32 Total = 0;
	for (const auto& Pair : ProgressMap)
	{
		if (Pair.Value.bCompleted)
		{
			if (const FUWAchievement* Def = Definitions.Find(Pair.Key))
			{
				Total += Def->Points;
			}
		}
	}
	return Total;
}

bool UUWAchievementSubsystem::IsCompleted(FGameplayTag AchievementTag) const
{
	if (const FUWAchievementProgress* Progress = ProgressMap.Find(AchievementTag))
	{
		return Progress->bCompleted;
	}
	return false;
}

void UUWAchievementSubsystem::CheckCompletion(FGameplayTag AchievementTag)
{
	FUWAchievementProgress* Progress = ProgressMap.Find(AchievementTag);
	if (!Progress || Progress->bCompleted)
	{
		return;
	}

	const FUWAchievement* Def = Definitions.Find(AchievementTag);
	if (!Def)
	{
		return;
	}

	if (Progress->CurrentCount >= Def->RequiredCount)
	{
		Progress->CurrentCount = Def->RequiredCount;
		Progress->bCompleted = true;
		Progress->CompletedTime = GetWorld()->GetTimeSeconds();

		OnAchievementUnlocked.Broadcast(*Def, *Progress);

		UE_LOG(LogUWProgression, Log, TEXT("UWAchievementSubsystem: Achievement '%s' unlocked! (%d pts)"),
			*Def->DisplayName.ToString(), Def->Points);
	}
}
