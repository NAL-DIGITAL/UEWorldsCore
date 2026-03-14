// Copyright NALWorlds Team. All Rights Reserved.

#include "Events/UWEventSubsystem.h"
#include "Social/UWModerationSubsystem.h"
#include "Social/UWTrustTracker.h"
#include "Economy/UWEconomySubsystem.h"
#include "Engine/World.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "TimerManager.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"

void UUWEventSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadData();
	InitializeDefaultEvents();

	// Set up event status checking (every minute)
	if (UWorld* World = GetGameInstance()->GetWorld())
	{
		World->GetTimerManager().SetTimer(
			EventUpdateTimerHandle,
			this,
			&UUWEventSubsystem::CheckEventStatuses,
			60.0f,
			true
		);

		// Playtime tracking (every minute)
		World->GetTimerManager().SetTimer(
			PlaytimeTimerHandle,
			this,
			&UUWEventSubsystem::UpdatePlaytime,
			60.0f,
			true
		);
	}
}

void UUWEventSubsystem::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			World->GetTimerManager().ClearTimer(EventUpdateTimerHandle);
			World->GetTimerManager().ClearTimer(PlaytimeTimerHandle);
		}
	}

	SaveData();
	Super::Deinitialize();
}

void UUWEventSubsystem::InitializeDefaultEvents()
{
	// Create some example events for testing
	FDateTime Now = FDateTime::UtcNow();

	// Daily Challenge Event
	FUWEventDefinition DailyEvent;
	DailyEvent.EventID = TEXT("daily_challenge");
	DailyEvent.DisplayName = NSLOCTEXT("Events", "DailyChallenge", "Daily Challenges");
	DailyEvent.Description = NSLOCTEXT("Events", "DailyChallengeDesc", "Complete daily challenges to earn rewards!");
	DailyEvent.Type = EUWWorldEventType::Daily;
	DailyEvent.StartTime = FDateTime(Now.GetYear(), Now.GetMonth(), Now.GetDay());
	DailyEvent.EndTime = DailyEvent.StartTime + FTimespan::FromDays(1);
	DailyEvent.ThemeColor = FLinearColor(0.2f, 0.8f, 0.4f);

	// Daily challenges
	FUWEventChallenge VisitChallenge;
	VisitChallenge.ChallengeID = FName("daily_visit");
	VisitChallenge.DisplayName = NSLOCTEXT("Events", "DailyVisit", "World Explorer");
	VisitChallenge.Description = NSLOCTEXT("Events", "DailyVisitDesc", "Visit 3 different worlds");
	VisitChallenge.Type = EUWChallengeType::VisitWorld;
	VisitChallenge.TargetAmount = 3;
	VisitChallenge.RewardPoints = 10;
	VisitChallenge.Order = 1;
	DailyEvent.Challenges.Add(VisitChallenge);

	FUWEventChallenge PlaytimeChallenge;
	PlaytimeChallenge.ChallengeID = FName("daily_playtime");
	PlaytimeChallenge.DisplayName = NSLOCTEXT("Events", "DailyPlaytime", "Time Spent");
	PlaytimeChallenge.Description = NSLOCTEXT("Events", "DailyPlaytimeDesc", "Spend 30 minutes in worlds");
	PlaytimeChallenge.Type = EUWChallengeType::PlayTime;
	PlaytimeChallenge.TargetAmount = 30;
	PlaytimeChallenge.RewardPoints = 15;
	PlaytimeChallenge.Order = 2;
	DailyEvent.Challenges.Add(PlaytimeChallenge);

	FUWEventChallenge SocialChallenge;
	SocialChallenge.ChallengeID = FName("daily_social");
	SocialChallenge.DisplayName = NSLOCTEXT("Events", "DailySocial", "Social Butterfly");
	SocialChallenge.Description = NSLOCTEXT("Events", "DailySocialDesc", "Meet 5 other players");
	SocialChallenge.Type = EUWChallengeType::Social;
	SocialChallenge.TargetAmount = 5;
	SocialChallenge.RewardPoints = 20;
	SocialChallenge.Order = 3;
	SocialChallenge.bOptional = true;
	DailyEvent.Challenges.Add(SocialChallenge);

	// Daily tiers
	FUWEventTier DailyTier1;
	DailyTier1.TierNumber = 1;
	DailyTier1.RequiredPoints = 10;
	DailyTier1.DisplayName = NSLOCTEXT("Events", "Tier1", "Bronze");
	FUWEventReward DailyReward1;
	DailyReward1.RewardID = FName("daily_reward_1");
	DailyReward1.DisplayName = NSLOCTEXT("Events", "SmallReward", "Small Coin Pouch");
	DailyReward1.Type = EUWRewardType::Currency;
	DailyReward1.Amount = 50;
	DailyReward1.Rarity = 1;
	DailyTier1.Rewards.Add(DailyReward1);
	DailyEvent.RewardTiers.Add(DailyTier1);

	FUWEventTier DailyTier2;
	DailyTier2.TierNumber = 2;
	DailyTier2.RequiredPoints = 25;
	DailyTier2.DisplayName = NSLOCTEXT("Events", "Tier2", "Silver");
	FUWEventReward DailyReward2;
	DailyReward2.RewardID = FName("daily_reward_2");
	DailyReward2.DisplayName = NSLOCTEXT("Events", "MediumReward", "Medium Coin Pouch");
	DailyReward2.Type = EUWRewardType::Currency;
	DailyReward2.Amount = 100;
	DailyReward2.Rarity = 2;
	DailyTier2.Rewards.Add(DailyReward2);
	DailyEvent.RewardTiers.Add(DailyTier2);

	FUWEventTier DailyTier3;
	DailyTier3.TierNumber = 3;
	DailyTier3.RequiredPoints = 45;
	DailyTier3.DisplayName = NSLOCTEXT("Events", "Tier3", "Gold");
	FUWEventReward DailyReward3;
	DailyReward3.RewardID = FName("daily_reward_3");
	DailyReward3.DisplayName = NSLOCTEXT("Events", "LargeReward", "Large Coin Pouch");
	DailyReward3.Type = EUWRewardType::Currency;
	DailyReward3.Amount = 200;
	DailyReward3.Rarity = 3;
	DailyTier3.Rewards.Add(DailyReward3);
	FUWEventReward DailyBonusReward;
	DailyBonusReward.RewardID = FName("daily_trust_bonus");
	DailyBonusReward.DisplayName = NSLOCTEXT("Events", "TrustBonus", "Trust Points");
	DailyBonusReward.Type = EUWRewardType::TrustPoints;
	DailyBonusReward.Amount = 10;
	DailyBonusReward.Rarity = 2;
	DailyTier3.Rewards.Add(DailyBonusReward);
	DailyEvent.RewardTiers.Add(DailyTier3);

	CachedEvents.Add(DailyEvent.EventID, DailyEvent);

	// Weekly Featured Event
	FUWEventDefinition WeeklyEvent;
	WeeklyEvent.EventID = TEXT("weekly_featured");
	WeeklyEvent.DisplayName = NSLOCTEXT("Events", "WeeklyFeatured", "Weekly Spotlight");
	WeeklyEvent.Description = NSLOCTEXT("Events", "WeeklyFeaturedDesc", "Explore featured worlds and earn exclusive rewards!");
	WeeklyEvent.Type = EUWWorldEventType::Weekly;

	// Start from beginning of current week (Monday)
	int32 DayOfWeek = (int32)Now.GetDayOfWeek();
	int32 DaysFromMonday = (DayOfWeek == 0) ? 6 : DayOfWeek - 1;
	WeeklyEvent.StartTime = FDateTime(Now.GetYear(), Now.GetMonth(), Now.GetDay()) - FTimespan::FromDays(DaysFromMonday);
	WeeklyEvent.EndTime = WeeklyEvent.StartTime + FTimespan::FromDays(7);
	WeeklyEvent.ThemeColor = FLinearColor(0.8f, 0.4f, 0.9f);

	FUWEventChallenge WeeklyVisit;
	WeeklyVisit.ChallengeID = FName("weekly_explore");
	WeeklyVisit.DisplayName = NSLOCTEXT("Events", "WeeklyExplore", "Grand Explorer");
	WeeklyVisit.Description = NSLOCTEXT("Events", "WeeklyExploreDesc", "Visit 20 different worlds this week");
	WeeklyVisit.Type = EUWChallengeType::VisitWorld;
	WeeklyVisit.TargetAmount = 20;
	WeeklyVisit.RewardPoints = 50;
	WeeklyEvent.Challenges.Add(WeeklyVisit);

	FUWEventChallenge WeeklyTime;
	WeeklyTime.ChallengeID = FName("weekly_time");
	WeeklyTime.DisplayName = NSLOCTEXT("Events", "WeeklyTime", "Dedicated Player");
	WeeklyTime.Description = NSLOCTEXT("Events", "WeeklyTimeDesc", "Spend 5 hours exploring");
	WeeklyTime.Type = EUWChallengeType::PlayTime;
	WeeklyTime.TargetAmount = 300; // 5 hours in minutes
	WeeklyTime.RewardPoints = 75;
	WeeklyEvent.Challenges.Add(WeeklyTime);

	FUWEventChallenge WeeklySocial;
	WeeklySocial.ChallengeID = FName("weekly_friends");
	WeeklySocial.DisplayName = NSLOCTEXT("Events", "WeeklyFriends", "Making Friends");
	WeeklySocial.Description = NSLOCTEXT("Events", "WeeklyFriendsDesc", "Meet 25 different players");
	WeeklySocial.Type = EUWChallengeType::Social;
	WeeklySocial.TargetAmount = 25;
	WeeklySocial.RewardPoints = 60;
	WeeklyEvent.Challenges.Add(WeeklySocial);

	// Weekly tiers
	FUWEventTier WeeklyTier1;
	WeeklyTier1.TierNumber = 1;
	WeeklyTier1.RequiredPoints = 50;
	WeeklyTier1.DisplayName = NSLOCTEXT("Events", "WeeklyTier1", "Adventurer");
	FUWEventReward WeeklyReward1;
	WeeklyReward1.RewardID = FName("weekly_coins_1");
	WeeklyReward1.DisplayName = NSLOCTEXT("Events", "WeeklyCoin1", "Coin Bundle");
	WeeklyReward1.Type = EUWRewardType::Currency;
	WeeklyReward1.Amount = 300;
	WeeklyReward1.Rarity = 2;
	WeeklyTier1.Rewards.Add(WeeklyReward1);
	WeeklyEvent.RewardTiers.Add(WeeklyTier1);

	FUWEventTier WeeklyTier2;
	WeeklyTier2.TierNumber = 2;
	WeeklyTier2.RequiredPoints = 125;
	WeeklyTier2.DisplayName = NSLOCTEXT("Events", "WeeklyTier2", "Veteran Explorer");
	FUWEventReward WeeklyReward2;
	WeeklyReward2.RewardID = FName("weekly_badge");
	WeeklyReward2.DisplayName = NSLOCTEXT("Events", "WeeklyBadge", "Weekly Participant Badge");
	WeeklyReward2.Type = EUWRewardType::Badge;
	WeeklyReward2.AssetReference = TEXT("Badge_WeeklyParticipant");
	WeeklyReward2.Rarity = 3;
	WeeklyTier2.Rewards.Add(WeeklyReward2);
	WeeklyEvent.RewardTiers.Add(WeeklyTier2);

	FUWEventTier WeeklyTier3;
	WeeklyTier3.TierNumber = 3;
	WeeklyTier3.RequiredPoints = 185;
	WeeklyTier3.DisplayName = NSLOCTEXT("Events", "WeeklyTier3", "Champion");
	FUWEventReward WeeklyReward3;
	WeeklyReward3.RewardID = FName("weekly_exclusive");
	WeeklyReward3.DisplayName = NSLOCTEXT("Events", "WeeklyExclusive", "Exclusive Cosmetic");
	WeeklyReward3.Type = EUWRewardType::Cosmetic;
	WeeklyReward3.AssetReference = TEXT("Cosmetic_WeeklyExclusive");
	WeeklyReward3.Rarity = 4;
	WeeklyTier3.Rewards.Add(WeeklyReward3);
	FUWEventReward WeeklyTrust;
	WeeklyTrust.RewardID = FName("weekly_trust");
	WeeklyTrust.DisplayName = NSLOCTEXT("Events", "WeeklyTrust", "Trust Points");
	WeeklyTrust.Type = EUWRewardType::TrustPoints;
	WeeklyTrust.Amount = 50;
	WeeklyTrust.Rarity = 3;
	WeeklyTier3.Rewards.Add(WeeklyTrust);
	WeeklyEvent.RewardTiers.Add(WeeklyTier3);

	CachedEvents.Add(WeeklyEvent.EventID, WeeklyEvent);
}

TArray<FUWEventSummary> UUWEventSubsystem::GetActiveEvents() const
{
	TArray<FUWEventSummary> Result;

	for (const auto& Pair : CachedEvents)
	{
		if (Pair.Value.GetStatus() == EUWWorldEventStatus::Active ||
			Pair.Value.GetStatus() == EUWWorldEventStatus::Ending)
		{
			Result.Add(CreateEventSummary(Pair.Value));
		}
	}

	return Result;
}

TArray<FUWEventSummary> UUWEventSubsystem::GetUpcomingEvents(int32 MaxCount) const
{
	TArray<FUWEventSummary> Result;

	for (const auto& Pair : CachedEvents)
	{
		if (Pair.Value.GetStatus() == EUWWorldEventStatus::Scheduled)
		{
			Result.Add(CreateEventSummary(Pair.Value));
		}
	}

	// Sort by start time
	Result.Sort([](const FUWEventSummary& A, const FUWEventSummary& B) {
		return A.TimeRemaining < B.TimeRemaining;
	});

	if (Result.Num() > MaxCount)
	{
		Result.SetNum(MaxCount);
	}

	return Result;
}

TArray<FUWEventSummary> UUWEventSubsystem::GetFeaturedEvents() const
{
	TArray<FUWEventSummary> Result;

	for (const auto& Pair : CachedEvents)
	{
		EUWWorldEventStatus Status = Pair.Value.GetStatus();
		if ((Status == EUWWorldEventStatus::Active || Status == EUWWorldEventStatus::Ending) &&
			!Pair.Value.bCommunityEvent)
		{
			Result.Add(CreateEventSummary(Pair.Value));
		}
	}

	return Result;
}

TArray<FUWEventSummary> UUWEventSubsystem::GetCommunityEvents() const
{
	TArray<FUWEventSummary> Result;

	for (const auto& Pair : CachedEvents)
	{
		if (Pair.Value.bCommunityEvent)
		{
			EUWWorldEventStatus Status = Pair.Value.GetStatus();
			if (Status == EUWWorldEventStatus::Active || Status == EUWWorldEventStatus::Ending ||
				Status == EUWWorldEventStatus::Scheduled)
			{
				Result.Add(CreateEventSummary(Pair.Value));
			}
		}
	}

	return Result;
}

bool UUWEventSubsystem::GetEvent(const FString& EventID, FUWEventDefinition& OutEvent) const
{
	if (const FUWEventDefinition* Event = CachedEvents.Find(EventID))
	{
		OutEvent = *Event;
		return true;
	}
	return false;
}

TArray<FUWEventSummary> UUWEventSubsystem::GetEventsForWorld(const FString& WorldID) const
{
	TArray<FUWEventSummary> Result;

	for (const auto& Pair : CachedEvents)
	{
		if (Pair.Value.FeaturedWorldIDs.Contains(WorldID))
		{
			EUWWorldEventStatus Status = Pair.Value.GetStatus();
			if (Status == EUWWorldEventStatus::Active || Status == EUWWorldEventStatus::Ending)
			{
				Result.Add(CreateEventSummary(Pair.Value));
			}
		}
	}

	return Result;
}

bool UUWEventSubsystem::JoinEvent(const FString& EventID)
{
	const FUWEventDefinition* Event = CachedEvents.Find(EventID);
	if (!Event)
	{
		return false;
	}

	EUWWorldEventStatus Status = Event->GetStatus();
	if (Status != EUWWorldEventStatus::Active && Status != EUWWorldEventStatus::Ending)
	{
		return false;
	}

	// Check if already participating
	if (Participations.Contains(EventID))
	{
		return true;
	}

	// Create participation
	FUWEventParticipation Participation;
	Participation.EventID = EventID;
	Participation.PlayerID = GetLocalPlayerID();
	Participation.JoinedAt = FDateTime::Now();

	// Initialize challenge progress
	for (const FUWEventChallenge& Challenge : Event->Challenges)
	{
		FUWChallengeProgressData Progress;
		Progress.ChallengeID = Challenge.ChallengeID;
		Progress.Status = EUWChallengeProgress::NotStarted;
		Progress.TargetProgress = Challenge.TargetAmount;
		Participation.ChallengeProgress.Add(Challenge.ChallengeID, Progress);
	}

	Participations.Add(EventID, Participation);

	// Record event participation as positive trust signal
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UWorld* World = GI->GetWorld())
		{
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (APawn* Pawn = PC->GetPawn())
				{
					if (UUWTrustTracker* TrustTracker = Pawn->FindComponentByClass<UUWTrustTracker>())
					{
						TrustTracker->ModifyTrustScore(1.0f, FString::Printf(TEXT("Joined event: %s"), *EventID));
					}
				}
			}
		}
	}

	OnEventJoined.Broadcast(EventID);
	SaveData();

	return true;
}

bool UUWEventSubsystem::LeaveEvent(const FString& EventID)
{
	if (!Participations.Contains(EventID))
	{
		return false;
	}

	Participations.Remove(EventID);
	SaveData();
	return true;
}

bool UUWEventSubsystem::IsParticipating(const FString& EventID) const
{
	return Participations.Contains(EventID);
}

bool UUWEventSubsystem::GetParticipation(const FString& EventID, FUWEventParticipation& OutData) const
{
	if (const FUWEventParticipation* Data = Participations.Find(EventID))
	{
		OutData = *Data;
		return true;
	}
	return false;
}

TArray<FUWEventParticipation> UUWEventSubsystem::GetAllParticipations() const
{
	TArray<FUWEventParticipation> Result;
	Participations.GenerateValueArray(Result);
	return Result;
}

bool UUWEventSubsystem::GetChallengeProgress(const FString& EventID, FName ChallengeID, FUWChallengeProgressData& OutProgress) const
{
	const FUWEventParticipation* Participation = Participations.Find(EventID);
	if (!Participation)
	{
		return false;
	}

	if (const FUWChallengeProgressData* Progress = Participation->ChallengeProgress.Find(ChallengeID))
	{
		OutProgress = *Progress;
		return true;
	}

	return false;
}

void UUWEventSubsystem::UpdateChallengeProgress(const FString& EventID, FName ChallengeID, int32 ProgressDelta)
{
	FUWEventParticipation* Participation = Participations.Find(EventID);
	if (!Participation)
	{
		return;
	}

	FUWChallengeProgressData* Progress = Participation->ChallengeProgress.Find(ChallengeID);
	if (!Progress)
	{
		return;
	}

	if (Progress->Status == EUWChallengeProgress::Completed)
	{
		return; // Already completed
	}

	// Start if not started
	if (Progress->Status == EUWChallengeProgress::NotStarted)
	{
		Progress->Status = EUWChallengeProgress::InProgress;
		Progress->StartedAt = FDateTime::Now();
	}

	// Update progress
	Progress->CurrentProgress = FMath::Min(Progress->CurrentProgress + ProgressDelta, Progress->TargetProgress);

	OnChallengeProgress.Broadcast(EventID, ChallengeID, Progress->CurrentProgress);

	// Check completion
	if (Progress->CurrentProgress >= Progress->TargetProgress)
	{
		Progress->Status = EUWChallengeProgress::Completed;
		Progress->CompletedAt = FDateTime::Now();

		// Find challenge and award points
		if (const FUWEventDefinition* Event = CachedEvents.Find(EventID))
		{
			for (const FUWEventChallenge& Challenge : Event->Challenges)
			{
				if (Challenge.ChallengeID == ChallengeID)
				{
					AwardChallengePoints(EventID, Challenge);
					break;
				}
			}
		}

		OnChallengeCompleted.Broadcast(EventID, ChallengeID);
	}

	SaveData();
}

void UUWEventSubsystem::SetChallengeProgress(const FString& EventID, FName ChallengeID, int32 NewProgress)
{
	FUWEventParticipation* Participation = Participations.Find(EventID);
	if (!Participation)
	{
		return;
	}

	FUWChallengeProgressData* Progress = Participation->ChallengeProgress.Find(ChallengeID);
	if (!Progress || Progress->Status == EUWChallengeProgress::Completed)
	{
		return;
	}

	int32 OldProgress = Progress->CurrentProgress;
	Progress->CurrentProgress = FMath::Clamp(NewProgress, 0, Progress->TargetProgress);

	if (Progress->CurrentProgress > OldProgress)
	{
		if (Progress->Status == EUWChallengeProgress::NotStarted)
		{
			Progress->Status = EUWChallengeProgress::InProgress;
			Progress->StartedAt = FDateTime::Now();
		}

		OnChallengeProgress.Broadcast(EventID, ChallengeID, Progress->CurrentProgress);

		if (Progress->CurrentProgress >= Progress->TargetProgress)
		{
			CompleteChallenge(EventID, ChallengeID);
		}
		else
		{
			SaveData();
		}
	}
}

void UUWEventSubsystem::CompleteChallenge(const FString& EventID, FName ChallengeID)
{
	FUWEventParticipation* Participation = Participations.Find(EventID);
	if (!Participation)
	{
		return;
	}

	FUWChallengeProgressData* Progress = Participation->ChallengeProgress.Find(ChallengeID);
	if (!Progress || Progress->Status == EUWChallengeProgress::Completed)
	{
		return;
	}

	Progress->CurrentProgress = Progress->TargetProgress;
	Progress->Status = EUWChallengeProgress::Completed;
	Progress->CompletedAt = FDateTime::Now();

	// Award points
	if (const FUWEventDefinition* Event = CachedEvents.Find(EventID))
	{
		for (const FUWEventChallenge& Challenge : Event->Challenges)
		{
			if (Challenge.ChallengeID == ChallengeID)
			{
				AwardChallengePoints(EventID, Challenge);
				break;
			}
		}
	}

	OnChallengeCompleted.Broadcast(EventID, ChallengeID);
	SaveData();
}

void UUWEventSubsystem::OnWorldEntered(const FString& WorldID)
{
	CurrentWorldID = WorldID;

	// Update visit challenges for all active participations
	for (auto& Pair : Participations)
	{
		const FUWEventDefinition* Event = CachedEvents.Find(Pair.Key);
		if (!Event)
		{
			continue;
		}

		EUWWorldEventStatus Status = Event->GetStatus();
		if (Status != EUWWorldEventStatus::Active && Status != EUWWorldEventStatus::Ending)
		{
			continue;
		}

		// Check visit challenges
		for (const FUWEventChallenge& Challenge : Event->Challenges)
		{
			if (Challenge.Type == EUWChallengeType::VisitWorld)
			{
				// Check if specific world or any world
				if (Challenge.TargetWorldID.IsEmpty() || Challenge.TargetWorldID == WorldID)
				{
					UpdateChallengeProgress(Pair.Key, Challenge.ChallengeID, 1);
				}
			}
		}
	}
}

void UUWEventSubsystem::OnScoreEarned(const FString& WorldID, int32 Score)
{
	for (auto& Pair : Participations)
	{
		const FUWEventDefinition* Event = CachedEvents.Find(Pair.Key);
		if (!Event)
		{
			continue;
		}

		for (const FUWEventChallenge& Challenge : Event->Challenges)
		{
			if (Challenge.Type == EUWChallengeType::Score)
			{
				if (Challenge.TargetWorldID.IsEmpty() || Challenge.TargetWorldID == WorldID)
				{
					UpdateChallengeProgress(Pair.Key, Challenge.ChallengeID, Score);
				}
			}
		}
	}
}

void UUWEventSubsystem::OnItemCollected(const FString& WorldID, FName ItemTag)
{
	for (auto& Pair : Participations)
	{
		const FUWEventDefinition* Event = CachedEvents.Find(Pair.Key);
		if (!Event)
		{
			continue;
		}

		for (const FUWEventChallenge& Challenge : Event->Challenges)
		{
			if (Challenge.Type == EUWChallengeType::CollectItems)
			{
				if (Challenge.TargetWorldID.IsEmpty() || Challenge.TargetWorldID == WorldID)
				{
					// Check if item matches required tags
					if (Challenge.RequiredTags.IsEmpty() ||
						Challenge.RequiredTags.HasTag(FGameplayTag::RequestGameplayTag(ItemTag)))
					{
						UpdateChallengeProgress(Pair.Key, Challenge.ChallengeID, 1);
					}
				}
			}
		}
	}
}

void UUWEventSubsystem::OnInteraction(const FString& WorldID, FName InteractionTag)
{
	for (auto& Pair : Participations)
	{
		const FUWEventDefinition* Event = CachedEvents.Find(Pair.Key);
		if (!Event)
		{
			continue;
		}

		for (const FUWEventChallenge& Challenge : Event->Challenges)
		{
			if (Challenge.Type == EUWChallengeType::Interact)
			{
				if (Challenge.TargetWorldID.IsEmpty() || Challenge.TargetWorldID == WorldID)
				{
					UpdateChallengeProgress(Pair.Key, Challenge.ChallengeID, 1);
				}
			}
		}
	}
}

void UUWEventSubsystem::OnPlayerMet(const FString& PlayerID)
{
	for (auto& Pair : Participations)
	{
		const FUWEventDefinition* Event = CachedEvents.Find(Pair.Key);
		if (!Event)
		{
			continue;
		}

		for (const FUWEventChallenge& Challenge : Event->Challenges)
		{
			if (Challenge.Type == EUWChallengeType::Social)
			{
				UpdateChallengeProgress(Pair.Key, Challenge.ChallengeID, 1);
			}
		}
	}
}

void UUWEventSubsystem::OnGameWon(const FString& WorldID)
{
	for (auto& Pair : Participations)
	{
		const FUWEventDefinition* Event = CachedEvents.Find(Pair.Key);
		if (!Event)
		{
			continue;
		}

		for (const FUWEventChallenge& Challenge : Event->Challenges)
		{
			if (Challenge.Type == EUWChallengeType::Win)
			{
				if (Challenge.TargetWorldID.IsEmpty() || Challenge.TargetWorldID == WorldID)
				{
					UpdateChallengeProgress(Pair.Key, Challenge.ChallengeID, 1);
				}
			}
		}
	}
}

TArray<FUWEventReward> UUWEventSubsystem::GetAvailableRewards(const FString& EventID) const
{
	TArray<FUWEventReward> Result;

	const FUWEventDefinition* Event = CachedEvents.Find(EventID);
	if (!Event)
	{
		return Result;
	}

	for (const FUWEventTier& Tier : Event->RewardTiers)
	{
		for (const FUWEventReward& Reward : Tier.Rewards)
		{
			Result.Add(Reward);
		}
	}

	return Result;
}

TArray<FUWEventReward> UUWEventSubsystem::GetClaimableRewards(const FString& EventID) const
{
	TArray<FUWEventReward> Result;

	const FUWEventDefinition* Event = CachedEvents.Find(EventID);
	const FUWEventParticipation* Participation = Participations.Find(EventID);

	if (!Event || !Participation)
	{
		return Result;
	}

	for (const FUWEventTier& Tier : Event->RewardTiers)
	{
		if (Participation->TotalPoints >= Tier.RequiredPoints)
		{
			for (const FUWEventReward& Reward : Tier.Rewards)
			{
				if (!Participation->ClaimedRewards.Contains(Reward.RewardID))
				{
					Result.Add(Reward);
				}
			}
		}
	}

	return Result;
}

bool UUWEventSubsystem::ClaimReward(const FString& EventID, FName RewardID)
{
	FUWEventParticipation* Participation = Participations.Find(EventID);
	const FUWEventDefinition* Event = CachedEvents.Find(EventID);

	if (!Participation || !Event)
	{
		return false;
	}

	// Check if already claimed
	if (Participation->ClaimedRewards.Contains(RewardID))
	{
		return false;
	}

	// Find reward and check if unlocked
	for (const FUWEventTier& Tier : Event->RewardTiers)
	{
		if (Participation->TotalPoints < Tier.RequiredPoints)
		{
			continue;
		}

		for (const FUWEventReward& Reward : Tier.Rewards)
		{
			if (Reward.RewardID == RewardID)
			{
				// Claim the reward
				Participation->ClaimedRewards.Add(RewardID);

				// Apply reward based on type
				switch (Reward.Type)
				{
				case EUWRewardType::TrustPoints:
				{
					if (const UGameInstance* GI = GetGameInstance())
					{
						if (const UWorld* World = GI->GetWorld())
						{
							if (APlayerController* PC = World->GetFirstPlayerController())
							{
								if (APawn* Pawn = PC->GetPawn())
								{
									if (UUWTrustTracker* TrustTracker = Pawn->FindComponentByClass<UUWTrustTracker>())
									{
										TrustTracker->ModifyTrustScore(static_cast<float>(Reward.Amount), FString::Printf(TEXT("Event reward: %s"), *EventID));
									}
								}
							}
						}
					}
					break;
				}

				case EUWRewardType::Currency:
				{
					if (UGameInstance* GI = GetGameInstance())
					{
						if (UUWEconomySubsystem* EconomySubsystem = GI->GetSubsystem<UUWEconomySubsystem>())
						{
							EconomySubsystem->AddCurrency(FName("Coins"), static_cast<int64>(Reward.Amount), EUWTransactionType::Reward);
						}
					}
					break;
				}

				default:
					// Other rewards would be handled by respective systems
					break;
				}

				OnRewardClaimed.Broadcast(EventID, RewardID);
				SaveData();
				return true;
			}
		}
	}

	return false;
}

int32 UUWEventSubsystem::ClaimAllRewards(const FString& EventID)
{
	TArray<FUWEventReward> Claimable = GetClaimableRewards(EventID);
	int32 ClaimedCount = 0;

	for (const FUWEventReward& Reward : Claimable)
	{
		if (ClaimReward(EventID, Reward.RewardID))
		{
			ClaimedCount++;
		}
	}

	return ClaimedCount;
}

bool UUWEventSubsystem::HasClaimedReward(const FString& EventID, FName RewardID) const
{
	const FUWEventParticipation* Participation = Participations.Find(EventID);
	if (!Participation)
	{
		return false;
	}

	return Participation->ClaimedRewards.Contains(RewardID);
}

TArray<FUWEventLeaderboardEntry> UUWEventSubsystem::GetLeaderboard(const FString& EventID, int32 Offset, int32 Count) const
{
	// In a real implementation, this would fetch from a server
	TArray<FUWEventLeaderboardEntry> Result;

	// For now, just return local player if participating
	const FUWEventParticipation* Participation = Participations.Find(EventID);
	if (Participation && Offset == 0)
	{
		FUWEventLeaderboardEntry Entry;
		Entry.Rank = 1;
		Entry.PlayerID = Participation->PlayerID;
		Entry.PlayerName = TEXT("You");
		Entry.Score = Participation->TotalPoints;
		Entry.TierReached = Participation->CurrentTier;

		int32 Completed = 0;
		for (const auto& Progress : Participation->ChallengeProgress)
		{
			if (Progress.Value.Status == EUWChallengeProgress::Completed)
			{
				Completed++;
			}
		}
		Entry.ChallengesCompleted = Completed;

		Result.Add(Entry);
	}

	return Result;
}

int32 UUWEventSubsystem::GetPlayerRank(const FString& EventID) const
{
	if (!Participations.Contains(EventID))
	{
		return 0; // Not participating
	}

	const FUWEventParticipation& MyParticipation = Participations[EventID];
	int32 MyScore = MyParticipation.TotalPoints;

	// Compute rank by counting leaderboard entries that outscore us
	TArray<FUWEventLeaderboardEntry> Leaderboard = GetLeaderboard(EventID, 0, 1000);
	int32 Rank = 1;
	for (const FUWEventLeaderboardEntry& Entry : Leaderboard)
	{
		if (Entry.PlayerID != MyParticipation.PlayerID && Entry.Score > MyScore)
		{
			Rank++;
		}
	}

	return Rank;
}

bool UUWEventSubsystem::CreateCommunityEvent(const FUWEventDefinition& EventDef, FString& OutEventID)
{
	// Generate unique ID
	OutEventID = FString::Printf(TEXT("community_%s"), *FGuid::NewGuid().ToString());

	FUWEventDefinition NewEvent = EventDef;
	NewEvent.EventID = OutEventID;
	NewEvent.bCommunityEvent = true;
	NewEvent.CreatorPlayerID = GetLocalPlayerID();

	CachedEvents.Add(OutEventID, NewEvent);
	SaveData();

	return true;
}

bool UUWEventSubsystem::EditCommunityEvent(const FString& EventID, const FUWEventDefinition& EventDef)
{
	FUWEventDefinition* Event = CachedEvents.Find(EventID);
	if (!Event || !Event->bCommunityEvent)
	{
		return false;
	}

	// Verify ownership
	if (Event->CreatorPlayerID != GetLocalPlayerID())
	{
		return false;
	}

	// Update event (preserve some fields)
	FString OriginalID = Event->EventID;
	FString OriginalCreator = Event->CreatorPlayerID;
	*Event = EventDef;
	Event->EventID = OriginalID;
	Event->CreatorPlayerID = OriginalCreator;
	Event->bCommunityEvent = true;

	SaveData();
	return true;
}

bool UUWEventSubsystem::CancelCommunityEvent(const FString& EventID)
{
	FUWEventDefinition* Event = CachedEvents.Find(EventID);
	if (!Event || !Event->bCommunityEvent)
	{
		return false;
	}

	// Verify ownership
	if (Event->CreatorPlayerID != GetLocalPlayerID())
	{
		return false;
	}

	CachedEvents.Remove(EventID);
	SaveData();
	return true;
}

void UUWEventSubsystem::CheckEventStatuses()
{
	FDateTime Now = FDateTime::UtcNow();

	for (auto& Pair : CachedEvents)
	{
		EUWWorldEventStatus OldStatus = Pair.Value.GetStatus();

		// Check for newly started events
		if (OldStatus == EUWWorldEventStatus::Active)
		{
			// Event just became active
			OnEventStarted.Broadcast(Pair.Key);
		}

		// Check for ended events
		if (OldStatus == EUWWorldEventStatus::Ended)
		{
			// Check if we were participating
			if (Participations.Contains(Pair.Key))
			{
				OnEventEnded.Broadcast(Pair.Key);
			}
		}
	}
}

void UUWEventSubsystem::UpdatePlaytime()
{
	// Update playtime for all active participations
	for (auto& Pair : Participations)
	{
		const FUWEventDefinition* Event = CachedEvents.Find(Pair.Key);
		if (!Event)
		{
			continue;
		}

		EUWWorldEventStatus Status = Event->GetStatus();
		if (Status != EUWWorldEventStatus::Active && Status != EUWWorldEventStatus::Ending)
		{
			continue;
		}

		Pair.Value.TimeSpentMinutes += 1.0f;

		// Update playtime challenges
		for (const FUWEventChallenge& Challenge : Event->Challenges)
		{
			if (Challenge.Type == EUWChallengeType::PlayTime)
			{
				if (Challenge.TargetWorldID.IsEmpty() || Challenge.TargetWorldID == CurrentWorldID)
				{
					UpdateChallengeProgress(Pair.Key, Challenge.ChallengeID, 1);
				}
			}
		}
	}
}

void UUWEventSubsystem::AwardChallengePoints(const FString& EventID, const FUWEventChallenge& Challenge)
{
	FUWEventParticipation* Participation = Participations.Find(EventID);
	if (!Participation)
	{
		return;
	}

	int32 OldTier = Participation->CurrentTier;
	Participation->TotalPoints += Challenge.RewardPoints;

	// Check tier progress
	if (const FUWEventDefinition* Event = CachedEvents.Find(EventID))
	{
		for (const FUWEventTier& Tier : Event->RewardTiers)
		{
			if (Participation->TotalPoints >= Tier.RequiredPoints && Tier.TierNumber > Participation->CurrentTier)
			{
				Participation->CurrentTier = Tier.TierNumber;
			}
		}
	}

	if (Participation->CurrentTier > OldTier)
	{
		OnTierReached.Broadcast(EventID, Participation->CurrentTier);
	}
}

void UUWEventSubsystem::CheckTierProgress(const FString& EventID)
{
	// Called when points change - already handled in AwardChallengePoints
}

FUWEventSummary UUWEventSubsystem::CreateEventSummary(const FUWEventDefinition& EventDef) const
{
	FUWEventSummary Summary;
	Summary.EventID = EventDef.EventID;
	Summary.DisplayName = EventDef.DisplayName;
	Summary.Type = EventDef.Type;
	Summary.Status = EventDef.GetStatus();
	Summary.Icon = EventDef.Icon;
	Summary.ThemeColor = EventDef.ThemeColor;
	Summary.TimeRemaining = EventDef.GetTimeRemaining();
	Summary.ChallengeCount = EventDef.Challenges.Num();

	// Check participation
	const FUWEventParticipation* Participation = Participations.Find(EventDef.EventID);
	Summary.bIsParticipating = Participation != nullptr;

	if (Participation)
	{
		// Calculate progress
		int32 CompletedChallenges = 0;
		for (const auto& Progress : Participation->ChallengeProgress)
		{
			if (Progress.Value.Status == EUWChallengeProgress::Completed)
			{
				CompletedChallenges++;
			}
		}

		if (EventDef.Challenges.Num() > 0)
		{
			Summary.PlayerProgress = (float)CompletedChallenges / (float)EventDef.Challenges.Num();
		}
	}

	return Summary;
}

void UUWEventSubsystem::LoadData()
{
	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("UWorlds");
	FString FilePath = SaveDir / TEXT("EventData.json");

	FString JsonString;
	if (FFileHelper::LoadFileToString(JsonString, *FilePath))
	{
		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);

		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			// Load participations
			if (JsonObject->HasField(TEXT("Participations")))
			{
				TArray<TSharedPtr<FJsonValue>> ParticipationArray = JsonObject->GetArrayField(TEXT("Participations"));
				for (const TSharedPtr<FJsonValue>& Value : ParticipationArray)
				{
					TSharedPtr<FJsonObject> PartObj = Value->AsObject();
					if (PartObj.IsValid())
					{
						FUWEventParticipation Participation;
						Participation.EventID = PartObj->GetStringField(TEXT("EventID"));
						Participation.PlayerID = PartObj->GetStringField(TEXT("PlayerID"));
						Participation.TotalPoints = PartObj->GetIntegerField(TEXT("TotalPoints"));
						Participation.CurrentTier = PartObj->GetIntegerField(TEXT("CurrentTier"));
						Participation.TimeSpentMinutes = PartObj->GetNumberField(TEXT("TimeSpentMinutes"));

						// Load claimed rewards
						if (PartObj->HasField(TEXT("ClaimedRewards")))
						{
							TArray<TSharedPtr<FJsonValue>> RewardArray = PartObj->GetArrayField(TEXT("ClaimedRewards"));
							for (const TSharedPtr<FJsonValue>& RewardValue : RewardArray)
							{
								Participation.ClaimedRewards.Add(FName(*RewardValue->AsString()));
							}
						}

						Participations.Add(Participation.EventID, Participation);
					}
				}
			}

			UE_LOG(LogTemp, Log, TEXT("UWEventSubsystem: Loaded event data"));
		}
	}
}

void UUWEventSubsystem::SaveData()
{
	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("UWorlds");
	IFileManager::Get().MakeDirectory(*SaveDir, true);

	TSharedPtr<FJsonObject> JsonObject = MakeShareable(new FJsonObject);

	// Save participations
	TArray<TSharedPtr<FJsonValue>> ParticipationArray;
	for (const auto& Pair : Participations)
	{
		TSharedPtr<FJsonObject> PartObj = MakeShareable(new FJsonObject);
		PartObj->SetStringField(TEXT("EventID"), Pair.Value.EventID);
		PartObj->SetStringField(TEXT("PlayerID"), Pair.Value.PlayerID);
		PartObj->SetNumberField(TEXT("TotalPoints"), Pair.Value.TotalPoints);
		PartObj->SetNumberField(TEXT("CurrentTier"), Pair.Value.CurrentTier);
		PartObj->SetNumberField(TEXT("TimeSpentMinutes"), Pair.Value.TimeSpentMinutes);

		TArray<TSharedPtr<FJsonValue>> RewardArray;
		for (const FName& RewardID : Pair.Value.ClaimedRewards)
		{
			RewardArray.Add(MakeShareable(new FJsonValueString(RewardID.ToString())));
		}
		PartObj->SetArrayField(TEXT("ClaimedRewards"), RewardArray);

		ParticipationArray.Add(MakeShareable(new FJsonValueObject(PartObj)));
	}
	JsonObject->SetArrayField(TEXT("Participations"), ParticipationArray);

	// Serialize and save
	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);

	FString FilePath = SaveDir / TEXT("EventData.json");
	FFileHelper::SaveStringToFile(OutputString, *FilePath);
}

FString UUWEventSubsystem::GetLocalPlayerID() const
{
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UWorld* World = GI->GetWorld())
		{
			if (const ULocalPlayer* LP = World->GetFirstLocalPlayerFromController())
			{
				FUniqueNetIdRepl NetId = LP->GetPreferredUniqueNetId();
				if (NetId.IsValid())
				{
					return NetId->ToString();
				}
			}
			// Fallback: use player controller's PlayerState
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (APlayerState* PS = PC->GetPlayerState<APlayerState>())
				{
					return FString::FromInt(PS->GetPlayerId());
				}
			}
		}
	}
	return TEXT("local_player");
}
