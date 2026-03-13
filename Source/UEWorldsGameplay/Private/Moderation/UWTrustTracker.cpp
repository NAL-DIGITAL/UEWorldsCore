// Copyright NALWorlds Team. All Rights Reserved.

#include "Moderation/UWTrustTracker.h"
#include "Moderation/UWModerationSubsystem.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Kismet/GameplayStatics.h"

// Static initialization
TMap<EUWTrustActivity, int32> UUWTrustTracker::ActivityPointValues;
TMap<EUWTrustActivity, float> UUWTrustTracker::ActivityCooldownDurations;

void UUWTrustTracker::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Get moderation subsystem
	ModerationSubsystem = GetGameInstance()->GetSubsystem<UUWModerationSubsystem>();

	InitializeActivityConfig();
	InitializeMilestones();
	LoadData();

	// Check daily login bonus
	CheckDailyLoginBonus();

	// Start session
	SessionStats = FUWSessionStats();

	// Set up playtime tracking (every minute)
	if (UWorld* World = GetGameInstance()->GetWorld())
	{
		World->GetTimerManager().SetTimer(
			PlaytimeTimerHandle,
			this,
			&UUWTrustTracker::OnPlaytimeTick,
			60.0f, // Every minute
			true
		);

		// Auto-save every 5 minutes
		World->GetTimerManager().SetTimer(
			AutoSaveTimerHandle,
			this,
			&UUWTrustTracker::SaveData,
			300.0f,
			true
		);
	}
}

void UUWTrustTracker::Deinitialize()
{
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			World->GetTimerManager().ClearTimer(PlaytimeTimerHandle);
			World->GetTimerManager().ClearTimer(AutoSaveTimerHandle);
		}
	}

	SaveData();
	Super::Deinitialize();
}

void UUWTrustTracker::InitializeActivityConfig()
{
	// Point values for each activity type (similar to VRChat)
	ActivityPointValues.Empty();
	ActivityPointValues.Add(EUWTrustActivity::SessionTime, 1);           // 1 point per minute (max 60/hour)
	ActivityPointValues.Add(EUWTrustActivity::WorldVisit, 5);            // First visit to a world
	ActivityPointValues.Add(EUWTrustActivity::WorldExplore, 2);          // Time spent in worlds
	ActivityPointValues.Add(EUWTrustActivity::FriendAdd, 10);            // Adding a friend
	ActivityPointValues.Add(EUWTrustActivity::FriendAccepted, 5);        // Friend request accepted
	ActivityPointValues.Add(EUWTrustActivity::KudosReceived, 15);        // Received kudos
	ActivityPointValues.Add(EUWTrustActivity::KudosGiven, 3);            // Gave kudos
	ActivityPointValues.Add(EUWTrustActivity::ContentUploaded, 50);      // Uploaded content
	ActivityPointValues.Add(EUWTrustActivity::ContentFeatured, 100);     // Content featured
	ActivityPointValues.Add(EUWTrustActivity::EventParticipation, 20);   // Event participation
	ActivityPointValues.Add(EUWTrustActivity::FirstLogin, 10);           // First login of day
	ActivityPointValues.Add(EUWTrustActivity::ConsecutiveLogin, 5);      // Per day streak
	ActivityPointValues.Add(EUWTrustActivity::ProfileCompleted, 25);     // Profile completion
	ActivityPointValues.Add(EUWTrustActivity::AvatarCustomized, 15);     // Avatar customization
	ActivityPointValues.Add(EUWTrustActivity::Verified, 100);            // Account verification
	ActivityPointValues.Add(EUWTrustActivity::Supporter, 50);            // Became supporter
	ActivityPointValues.Add(EUWTrustActivity::ReportValidated, 20);      // Valid report
	ActivityPointValues.Add(EUWTrustActivity::CommunityHelper, 25);      // Community help

	// Cooldown durations (in seconds)
	ActivityCooldownDurations.Empty();
	ActivityCooldownDurations.Add(EUWTrustActivity::SessionTime, 60.0f);       // 1 minute
	ActivityCooldownDurations.Add(EUWTrustActivity::WorldVisit, 0.0f);         // No cooldown (tracked by ID)
	ActivityCooldownDurations.Add(EUWTrustActivity::WorldExplore, 300.0f);     // 5 minutes
	ActivityCooldownDurations.Add(EUWTrustActivity::FriendAdd, 0.0f);          // No cooldown
	ActivityCooldownDurations.Add(EUWTrustActivity::FriendAccepted, 0.0f);     // No cooldown
	ActivityCooldownDurations.Add(EUWTrustActivity::KudosReceived, 0.0f);      // No cooldown
	ActivityCooldownDurations.Add(EUWTrustActivity::KudosGiven, 86400.0f);     // 24 hours per player
	ActivityCooldownDurations.Add(EUWTrustActivity::ContentUploaded, 0.0f);    // No cooldown
	ActivityCooldownDurations.Add(EUWTrustActivity::ContentFeatured, 0.0f);    // No cooldown
	ActivityCooldownDurations.Add(EUWTrustActivity::EventParticipation, 3600.0f); // 1 hour
	ActivityCooldownDurations.Add(EUWTrustActivity::FirstLogin, 86400.0f);     // 24 hours
	ActivityCooldownDurations.Add(EUWTrustActivity::ConsecutiveLogin, 86400.0f); // 24 hours
	ActivityCooldownDurations.Add(EUWTrustActivity::ProfileCompleted, 0.0f);   // One-time
	ActivityCooldownDurations.Add(EUWTrustActivity::AvatarCustomized, 3600.0f); // 1 hour
	ActivityCooldownDurations.Add(EUWTrustActivity::Verified, 0.0f);           // One-time
	ActivityCooldownDurations.Add(EUWTrustActivity::Supporter, 0.0f);          // One-time
	ActivityCooldownDurations.Add(EUWTrustActivity::ReportValidated, 0.0f);    // No cooldown
	ActivityCooldownDurations.Add(EUWTrustActivity::CommunityHelper, 3600.0f); // 1 hour
}

void UUWTrustTracker::InitializeMilestones()
{
	Milestones.Empty();

	// New User milestone
	FUWTrustMilestone NewUserMilestone;
	NewUserMilestone.MilestoneID = FName("NewUser");
	NewUserMilestone.DisplayName = NSLOCTEXT("Trust", "NewUser", "New User");
	NewUserMilestone.Description = NSLOCTEXT("Trust", "NewUserDesc", "Welcome to the community! You've started your journey.");
	NewUserMilestone.RequiredScore = 50;
	NewUserMilestone.UnlocksRank = EUWTrustRank::NewUser;
	Milestones.Add(NewUserMilestone);

	// User milestone
	FUWTrustMilestone UserMilestone;
	UserMilestone.MilestoneID = FName("User");
	UserMilestone.DisplayName = NSLOCTEXT("Trust", "User", "User");
	UserMilestone.Description = NSLOCTEXT("Trust", "UserDesc", "You're becoming part of the community!");
	UserMilestone.RequiredScore = 200;
	UserMilestone.UnlocksRank = EUWTrustRank::User;
	Milestones.Add(UserMilestone);

	// Known User milestone
	FUWTrustMilestone KnownMilestone;
	KnownMilestone.MilestoneID = FName("Known");
	KnownMilestone.DisplayName = NSLOCTEXT("Trust", "Known", "Known User");
	KnownMilestone.Description = NSLOCTEXT("Trust", "KnownDesc", "People are starting to recognize you!");
	KnownMilestone.RequiredScore = 400;
	KnownMilestone.UnlocksRank = EUWTrustRank::Known;
	Milestones.Add(KnownMilestone);

	// Trusted milestone
	FUWTrustMilestone TrustedMilestone;
	TrustedMilestone.MilestoneID = FName("Trusted");
	TrustedMilestone.DisplayName = NSLOCTEXT("Trust", "Trusted", "Trusted User");
	TrustedMilestone.Description = NSLOCTEXT("Trust", "TrustedDesc", "You've proven yourself as a valuable community member!");
	TrustedMilestone.RequiredScore = 600;
	TrustedMilestone.UnlocksRank = EUWTrustRank::Trusted;
	Milestones.Add(TrustedMilestone);

	// Veteran milestone
	FUWTrustMilestone VeteranMilestone;
	VeteranMilestone.MilestoneID = FName("Veteran");
	VeteranMilestone.DisplayName = NSLOCTEXT("Trust", "Veteran", "Veteran");
	VeteranMilestone.Description = NSLOCTEXT("Trust", "VeteranDesc", "A pillar of the community with extensive experience!");
	VeteranMilestone.RequiredScore = 800;
	VeteranMilestone.UnlocksRank = EUWTrustRank::Veteran;
	Milestones.Add(VeteranMilestone);

	// Special milestones
	FUWTrustMilestone ExplorerMilestone;
	ExplorerMilestone.MilestoneID = FName("Explorer");
	ExplorerMilestone.DisplayName = NSLOCTEXT("Trust", "Explorer", "World Explorer");
	ExplorerMilestone.Description = NSLOCTEXT("Trust", "ExplorerDesc", "Visited 50 different worlds!");
	ExplorerMilestone.RequiredScore = 250; // 50 worlds * 5 points
	ExplorerMilestone.UnlocksRank = EUWTrustRank::Visitor; // Badge only, no rank
	Milestones.Add(ExplorerMilestone);

	FUWTrustMilestone SocialMilestone;
	SocialMilestone.MilestoneID = FName("SocialButterfly");
	SocialMilestone.DisplayName = NSLOCTEXT("Trust", "Social", "Social Butterfly");
	SocialMilestone.Description = NSLOCTEXT("Trust", "SocialDesc", "Made 25 friends!");
	SocialMilestone.RequiredScore = 250; // 25 friends * 10 points
	SocialMilestone.UnlocksRank = EUWTrustRank::Visitor;
	Milestones.Add(SocialMilestone);

	FUWTrustMilestone CreatorMilestone;
	CreatorMilestone.MilestoneID = FName("Creator");
	CreatorMilestone.DisplayName = NSLOCTEXT("Trust", "Creator", "Content Creator");
	CreatorMilestone.Description = NSLOCTEXT("Trust", "CreatorDesc", "Uploaded 5 pieces of content!");
	CreatorMilestone.RequiredScore = 250; // 5 content * 50 points
	CreatorMilestone.UnlocksRank = EUWTrustRank::Visitor;
	Milestones.Add(CreatorMilestone);
}

void UUWTrustTracker::RecordActivity(EUWTrustActivity Activity, const FString& Context)
{
	int32 Points = GetPointsForActivity(Activity);
	if (Points > 0)
	{
		AwardPoints(Activity, Points, Context);
	}
}

void UUWTrustTracker::RecordWorldVisit(const FString& WorldID)
{
	if (WorldID.IsEmpty())
	{
		return;
	}

	// Check if this is a new world for this session
	if (!SessionStats.VisitedWorldIDs.Contains(WorldID))
	{
		SessionStats.VisitedWorldIDs.Add(WorldID);
		SessionStats.WorldsVisitedThisSession++;

		// Update trust data
		if (ModerationSubsystem.IsValid())
		{
			FUWTrustData TrustData = ModerationSubsystem->GetLocalTrustData();
			TrustData.WorldsVisited++;
			ModerationSubsystem->UpdateTrustData(TrustData);
		}

		// Award points for new world visit
		AwardPoints(EUWTrustActivity::WorldVisit, GetPointsForActivity(EUWTrustActivity::WorldVisit), WorldID);
	}

	// Award exploration points (with cooldown)
	AwardPoints(EUWTrustActivity::WorldExplore, GetPointsForActivity(EUWTrustActivity::WorldExplore), WorldID);
}

void UUWTrustTracker::RecordPlayerInteraction(const FString& PlayerID, bool bPositive)
{
	if (PlayerID.IsEmpty())
	{
		return;
	}

	// Track met players this session
	if (!SessionStats.MetPlayerIDs.Contains(PlayerID))
	{
		SessionStats.MetPlayerIDs.Add(PlayerID);
		SessionStats.PlayersMetThisSession++;
	}

	if (bPositive)
	{
		// Record receiving kudos
		AwardPoints(EUWTrustActivity::KudosReceived, GetPointsForActivity(EUWTrustActivity::KudosReceived), PlayerID);

		// Update positive interactions count
		if (ModerationSubsystem.IsValid())
		{
			FUWTrustData TrustData = ModerationSubsystem->GetLocalTrustData();
			TrustData.PositiveInteractions++;
			ModerationSubsystem->UpdateTrustData(TrustData);
		}
	}
}

void UUWTrustTracker::RecordContentCreation(const FString& ContentType, const FString& ContentID)
{
	if (ContentID.IsEmpty())
	{
		return;
	}

	// Award content creation points
	AwardPoints(EUWTrustActivity::ContentUploaded, GetPointsForActivity(EUWTrustActivity::ContentUploaded),
		FString::Printf(TEXT("%s:%s"), *ContentType, *ContentID));

	// Update content created count
	if (ModerationSubsystem.IsValid())
	{
		FUWTrustData TrustData = ModerationSubsystem->GetLocalTrustData();
		TrustData.ContentCreated++;
		ModerationSubsystem->UpdateTrustData(TrustData);
	}
}

FUWTrustProgress UUWTrustTracker::GetTrustProgress() const
{
	FUWTrustProgress Progress;

	if (ModerationSubsystem.IsValid())
	{
		FUWTrustData TrustData = ModerationSubsystem->GetLocalTrustData();
		Progress.CurrentRank = TrustData.TrustRank;
		Progress.CurrentScore = TrustData.TrustPoints;
	}

	Progress.NextRank = GetNextRank(Progress.CurrentRank);
	Progress.ScoreForCurrentRank = GetScoreForRank(Progress.CurrentRank);
	Progress.ScoreForNextRank = GetScoreForRank(Progress.NextRank);

	// Calculate progress percentage
	int32 RangeStart = Progress.ScoreForCurrentRank;
	int32 RangeEnd = Progress.ScoreForNextRank;
	int32 Range = RangeEnd - RangeStart;

	if (Range > 0)
	{
		int32 ProgressInRange = Progress.CurrentScore - RangeStart;
		Progress.ProgressPercent = FMath::Clamp((float)ProgressInRange / (float)Range, 0.0f, 1.0f);
	}
	else
	{
		Progress.ProgressPercent = 1.0f; // Max rank
	}

	// Get recent activities
	Progress.RecentActivities = GetActivityHistory(5);

	return Progress;
}

int32 UUWTrustTracker::GetPointsForActivity(EUWTrustActivity Activity) const
{
	if (const int32* Points = ActivityPointValues.Find(Activity))
	{
		return *Points;
	}
	return 0;
}

FText UUWTrustTracker::GetActivityDisplayName(EUWTrustActivity Activity) const
{
	switch (Activity)
	{
	case EUWTrustActivity::SessionTime:
		return NSLOCTEXT("Trust", "SessionTime", "Time Online");
	case EUWTrustActivity::WorldVisit:
		return NSLOCTEXT("Trust", "WorldVisit", "World Discovery");
	case EUWTrustActivity::WorldExplore:
		return NSLOCTEXT("Trust", "WorldExplore", "World Exploration");
	case EUWTrustActivity::FriendAdd:
		return NSLOCTEXT("Trust", "FriendAdd", "Made a Friend");
	case EUWTrustActivity::FriendAccepted:
		return NSLOCTEXT("Trust", "FriendAccepted", "Friend Request Accepted");
	case EUWTrustActivity::KudosReceived:
		return NSLOCTEXT("Trust", "KudosReceived", "Received Kudos");
	case EUWTrustActivity::KudosGiven:
		return NSLOCTEXT("Trust", "KudosGiven", "Gave Kudos");
	case EUWTrustActivity::ContentUploaded:
		return NSLOCTEXT("Trust", "ContentUploaded", "Content Uploaded");
	case EUWTrustActivity::ContentFeatured:
		return NSLOCTEXT("Trust", "ContentFeatured", "Content Featured");
	case EUWTrustActivity::EventParticipation:
		return NSLOCTEXT("Trust", "EventParticipation", "Event Participation");
	case EUWTrustActivity::FirstLogin:
		return NSLOCTEXT("Trust", "FirstLogin", "Daily Login");
	case EUWTrustActivity::ConsecutiveLogin:
		return NSLOCTEXT("Trust", "ConsecutiveLogin", "Login Streak");
	case EUWTrustActivity::ProfileCompleted:
		return NSLOCTEXT("Trust", "ProfileCompleted", "Profile Completed");
	case EUWTrustActivity::AvatarCustomized:
		return NSLOCTEXT("Trust", "AvatarCustomized", "Avatar Customized");
	case EUWTrustActivity::Verified:
		return NSLOCTEXT("Trust", "Verified", "Account Verified");
	case EUWTrustActivity::Supporter:
		return NSLOCTEXT("Trust", "Supporter", "Became Supporter");
	case EUWTrustActivity::ReportValidated:
		return NSLOCTEXT("Trust", "ReportValidated", "Valid Report");
	case EUWTrustActivity::CommunityHelper:
		return NSLOCTEXT("Trust", "CommunityHelper", "Community Helper");
	default:
		return FText::GetEmpty();
	}
}

TArray<FUWTrustActivityRecord> UUWTrustTracker::GetActivityHistory(int32 Count) const
{
	TArray<FUWTrustActivityRecord> Result;
	int32 StartIndex = FMath::Max(0, ActivityHistory.Num() - Count);

	for (int32 i = ActivityHistory.Num() - 1; i >= StartIndex && Result.Num() < Count; --i)
	{
		Result.Add(ActivityHistory[i]);
	}

	return Result;
}

bool UUWTrustTracker::CheckDailyLoginBonus()
{
	FDateTime Now = FDateTime::Now();
	FDateTime Today = FDateTime(Now.GetYear(), Now.GetMonth(), Now.GetDay());
	FDateTime LastLoginDay = FDateTime(LastLoginDate.GetYear(), LastLoginDate.GetMonth(), LastLoginDate.GetDay());

	// Check if this is a new day
	if (Today > LastLoginDay)
	{
		// Award daily login bonus
		AwardPoints(EUWTrustActivity::FirstLogin, GetPointsForActivity(EUWTrustActivity::FirstLogin), TEXT(""));

		// Check login streak
		FTimespan TimeSinceLastLogin = Today - LastLoginDay;
		if (TimeSinceLastLogin.GetTotalDays() <= 1.0)
		{
			// Consecutive day
			LoginStreak++;
			int32 StreakBonus = GetPointsForActivity(EUWTrustActivity::ConsecutiveLogin) * FMath::Min(LoginStreak, 7);
			AwardPoints(EUWTrustActivity::ConsecutiveLogin, StreakBonus, FString::Printf(TEXT("Day %d"), LoginStreak));
		}
		else
		{
			// Streak broken
			LoginStreak = 1;
		}

		LastLoginDate = Now;
		SaveData();
		return true;
	}

	return false;
}

int32 UUWTrustTracker::GetScoreForRank(EUWTrustRank Rank) const
{
	switch (Rank)
	{
	case EUWTrustRank::Visitor:
		return 0;
	case EUWTrustRank::NewUser:
		return 50;
	case EUWTrustRank::User:
		return 200;
	case EUWTrustRank::Known:
		return 400;
	case EUWTrustRank::Trusted:
		return 600;
	case EUWTrustRank::Veteran:
		return 800;
	case EUWTrustRank::Developer:
		return 1000; // Special rank
	default:
		return 0;
	}
}

EUWTrustRank UUWTrustTracker::GetNextRank(EUWTrustRank CurrentRank) const
{
	switch (CurrentRank)
	{
	case EUWTrustRank::Visitor:
		return EUWTrustRank::NewUser;
	case EUWTrustRank::NewUser:
		return EUWTrustRank::User;
	case EUWTrustRank::User:
		return EUWTrustRank::Known;
	case EUWTrustRank::Known:
		return EUWTrustRank::Trusted;
	case EUWTrustRank::Trusted:
		return EUWTrustRank::Veteran;
	case EUWTrustRank::Veteran:
	case EUWTrustRank::Developer:
		return CurrentRank; // Max rank
	default:
		return EUWTrustRank::NewUser;
	}
}

void UUWTrustTracker::OnPlaytimeTick()
{
	AccumulatedPlaytimeMinutes += 1.0f;
	SessionStats.SessionDurationMinutes += 1.0f;

	// Update trust data with playtime
	if (ModerationSubsystem.IsValid())
	{
		FUWTrustData TrustData = ModerationSubsystem->GetLocalTrustData();
		TrustData.TotalPlaytimeHours = AccumulatedPlaytimeMinutes / 60.0f;
		ModerationSubsystem->UpdateTrustData(TrustData);
	}

	// Award session time points (1 point per minute, up to 60 per hour)
	AwardPoints(EUWTrustActivity::SessionTime, GetPointsForActivity(EUWTrustActivity::SessionTime), TEXT(""));
}

bool UUWTrustTracker::AwardPoints(EUWTrustActivity Activity, int32 Points, const FString& Context)
{
	if (Points <= 0)
	{
		return false;
	}

	// Check cooldown
	if (IsOnCooldown(Activity))
	{
		return false;
	}

	// Award points through moderation subsystem
	if (ModerationSubsystem.IsValid())
	{
		EUWTrustRank OldRank = ModerationSubsystem->GetLocalTrustRank();
		ModerationSubsystem->AddTrustPoints(Points);
		EUWTrustRank NewRank = ModerationSubsystem->GetLocalTrustRank();

		// Check for rank up
		if (NewRank != OldRank)
		{
			OnRankChanged(OldRank, NewRank);
		}
	}

	// Record activity
	FUWTrustActivityRecord Record;
	Record.Activity = Activity;
	Record.PointsEarned = Points;
	Record.Context = Context;
	Record.Timestamp = FDateTime::Now();
	ActivityHistory.Add(Record);

	// Limit history size
	if (ActivityHistory.Num() > 1000)
	{
		ActivityHistory.RemoveAt(0, ActivityHistory.Num() - 1000);
	}

	// Update session stats
	SessionStats.PointsEarnedThisSession += Points;

	// Set cooldown
	SetCooldown(Activity);

	// Fire event
	OnTrustPointsEarned.Broadcast(Activity, Points);

	// Check milestones
	CheckMilestones();

	return true;
}

bool UUWTrustTracker::IsOnCooldown(EUWTrustActivity Activity) const
{
	if (const FDateTime* LastTime = ActivityCooldowns.Find(Activity))
	{
		float CooldownDuration = 0.0f;
		if (const float* Duration = ActivityCooldownDurations.Find(Activity))
		{
			CooldownDuration = *Duration;
		}

		if (CooldownDuration > 0.0f)
		{
			FTimespan TimeSince = FDateTime::Now() - *LastTime;
			return TimeSince.GetTotalSeconds() < CooldownDuration;
		}
	}

	return false;
}

void UUWTrustTracker::SetCooldown(EUWTrustActivity Activity)
{
	ActivityCooldowns.Add(Activity, FDateTime::Now());
}

void UUWTrustTracker::CheckMilestones()
{
	if (!ModerationSubsystem.IsValid())
	{
		return;
	}

	FUWTrustData TrustData = ModerationSubsystem->GetLocalTrustData();

	for (FUWTrustMilestone& Milestone : Milestones)
	{
		if (!Milestone.bAchieved && TrustData.TrustPoints >= Milestone.RequiredScore)
		{
			Milestone.bAchieved = true;
			Milestone.AchievedAt = FDateTime::Now();
			OnTrustMilestoneAchieved.Broadcast(Milestone);
		}
	}
}

void UUWTrustTracker::OnRankChanged(EUWTrustRank OldRank, EUWTrustRank NewRank)
{
	if (NewRank > OldRank)
	{
		OnTrustRankUp.Broadcast(OldRank, NewRank);
	}
}

void UUWTrustTracker::LoadData()
{
	// Load from save game using UGameplayStatics
	FString SlotName = TEXT("TrustTracker");

	if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		// For now, use game variables from a potential save system
		// In production, this would load from a proper save file
	}

	// Initialize with defaults if no save found
	LastLoginDate = FDateTime::Now() - FTimespan::FromDays(1); // Yesterday
	LoginStreak = 0;
	AccumulatedPlaytimeMinutes = 0.0f;
}

void UUWTrustTracker::SaveData()
{
	// Save using UGameplayStatics
	// In production, this would save to a proper save file
}
