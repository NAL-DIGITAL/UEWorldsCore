// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWModerationTypes.h"
#include "UWTrustTracker.generated.h"

class UUWModerationSubsystem;

// Trust activity types that earn points
UENUM(BlueprintType)
enum class EUWTrustActivity : uint8
{
	None,
	SessionTime,			// Time spent online
	WorldVisit,				// Visiting a new world
	WorldExplore,			// Spending time in worlds
	FriendAdd,				// Adding a friend
	FriendAccepted,			// Friend request accepted
	KudosReceived,			// Received positive feedback
	KudosGiven,				// Gave positive feedback
	ContentUploaded,		// Uploaded avatar/world
	ContentFeatured,		// Content was featured
	EventParticipation,		// Participated in event
	FirstLogin,				// First login of the day
	ConsecutiveLogin,		// Login streak bonus
	ProfileCompleted,		// Filled out profile
	AvatarCustomized,		// Customized avatar
	Verified,				// Account verified
	Supporter,				// Became supporter
	ReportValidated,		// Valid report submitted
	CommunityHelper,		// Helped another player
	Max UMETA(Hidden)
};

// Trust activity record
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWTrustActivityRecord
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	EUWTrustActivity Activity = EUWTrustActivity::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	int32 PointsEarned = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	FDateTime Timestamp;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	FString Context; // World ID, player ID, etc.

	FUWTrustActivityRecord() : Timestamp(FDateTime::Now()) {}
};

// Trust milestone
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWTrustMilestone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	FName MilestoneID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	int32 RequiredScore = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	EUWTrustRank UnlocksRank = EUWTrustRank::Visitor;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	bool bAchieved = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trust")
	FDateTime AchievedAt;
};

// Trust progress for UI display
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWTrustProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	EUWTrustRank CurrentRank = EUWTrustRank::Visitor;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	EUWTrustRank NextRank = EUWTrustRank::NewUser;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	int32 CurrentScore = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	int32 ScoreForCurrentRank = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	int32 ScoreForNextRank = 0;

	// Progress towards next rank (0-1)
	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	float ProgressPercent = 0.0f;

	// Recent activities
	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	TArray<FUWTrustActivityRecord> RecentActivities;
};

// Session statistics
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWSessionStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	FDateTime SessionStartTime;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	float SessionDurationMinutes = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	int32 WorldsVisitedThisSession = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	int32 PlayersMetThisSession = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	int32 PointsEarnedThisSession = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	TSet<FString> VisitedWorldIDs;

	UPROPERTY(BlueprintReadOnly, Category = "Trust")
	TSet<FString> MetPlayerIDs;

	FUWSessionStats() : SessionStartTime(FDateTime::Now()) {}
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTrustPointsEarned, EUWTrustActivity, Activity, int32, Points);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTrustMilestoneAchieved, const FUWTrustMilestone&, Milestone);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTrustRankUp, EUWTrustRank, OldRank, EUWTrustRank, NewRank);

/**
 * UWTrustTracker - Automatic trust point tracking like VRChat
 * Tracks player activity and awards trust points over time
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWTrustTracker : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// --- Activity Recording ---

	// Record an activity (called by various systems)
	UFUNCTION(BlueprintCallable, Category = "Trust")
	void RecordActivity(EUWTrustActivity Activity, const FString& Context = TEXT(""));

	// Record world visit
	UFUNCTION(BlueprintCallable, Category = "Trust")
	void RecordWorldVisit(const FString& WorldID);

	// Record player interaction
	UFUNCTION(BlueprintCallable, Category = "Trust")
	void RecordPlayerInteraction(const FString& PlayerID, bool bPositive);

	// Record content creation
	UFUNCTION(BlueprintCallable, Category = "Trust")
	void RecordContentCreation(const FString& ContentType, const FString& ContentID);

	// --- Progress Queries ---

	// Get trust progress for UI
	UFUNCTION(BlueprintPure, Category = "Trust")
	FUWTrustProgress GetTrustProgress() const;

	// Get session stats
	UFUNCTION(BlueprintPure, Category = "Trust")
	FUWSessionStats GetSessionStats() const { return SessionStats; }

	// Get points for activity type
	UFUNCTION(BlueprintPure, Category = "Trust")
	int32 GetPointsForActivity(EUWTrustActivity Activity) const;

	// Get activity display name
	UFUNCTION(BlueprintPure, Category = "Trust")
	FText GetActivityDisplayName(EUWTrustActivity Activity) const;

	// Get all milestones
	UFUNCTION(BlueprintPure, Category = "Trust")
	TArray<FUWTrustMilestone> GetMilestones() const { return Milestones; }

	// Get activity history (last N activities)
	UFUNCTION(BlueprintPure, Category = "Trust")
	TArray<FUWTrustActivityRecord> GetActivityHistory(int32 Count = 20) const;

	// --- Daily/Streak Bonuses ---

	// Check and apply daily login bonus
	UFUNCTION(BlueprintCallable, Category = "Trust")
	bool CheckDailyLoginBonus();

	// Get current login streak
	UFUNCTION(BlueprintPure, Category = "Trust")
	int32 GetLoginStreak() const { return LoginStreak; }

	// Get last login date
	UFUNCTION(BlueprintPure, Category = "Trust")
	FDateTime GetLastLoginDate() const { return LastLoginDate; }

	// --- Score Thresholds ---

	// Get score required for rank
	UFUNCTION(BlueprintPure, Category = "Trust")
	int32 GetScoreForRank(EUWTrustRank Rank) const;

	// Get next rank after current
	UFUNCTION(BlueprintPure, Category = "Trust")
	EUWTrustRank GetNextRank(EUWTrustRank CurrentRank) const;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Trust|Events")
	FOnTrustPointsEarned OnTrustPointsEarned;

	UPROPERTY(BlueprintAssignable, Category = "Trust|Events")
	FOnTrustMilestoneAchieved OnTrustMilestoneAchieved;

	UPROPERTY(BlueprintAssignable, Category = "Trust|Events")
	FOnTrustRankUp OnTrustRankUp;

protected:
	// Reference to moderation subsystem
	UPROPERTY()
	TWeakObjectPtr<UUWModerationSubsystem> ModerationSubsystem;

	// Session stats
	UPROPERTY()
	FUWSessionStats SessionStats;

	// Activity history
	UPROPERTY()
	TArray<FUWTrustActivityRecord> ActivityHistory;

	// Milestones
	UPROPERTY()
	TArray<FUWTrustMilestone> Milestones;

	// Login tracking
	UPROPERTY()
	FDateTime LastLoginDate;

	UPROPERTY()
	int32 LoginStreak = 0;

	// Playtime tracking
	FTimerHandle PlaytimeTimerHandle;
	float AccumulatedPlaytimeMinutes = 0.0f;

	// Cooldowns for activity types (prevent spam)
	TMap<EUWTrustActivity, FDateTime> ActivityCooldowns;

	// Points awarded per activity type
	static TMap<EUWTrustActivity, int32> ActivityPointValues;

	// Cooldown durations per activity type (seconds)
	static TMap<EUWTrustActivity, float> ActivityCooldownDurations;

	// Initialize point values and cooldowns
	void InitializeActivityConfig();

	// Initialize milestones
	void InitializeMilestones();

	// Called periodically to track playtime
	void OnPlaytimeTick();

	// Award points for activity (with cooldown check)
	bool AwardPoints(EUWTrustActivity Activity, int32 Points, const FString& Context);

	// Check if activity is on cooldown
	bool IsOnCooldown(EUWTrustActivity Activity) const;

	// Set cooldown for activity
	void SetCooldown(EUWTrustActivity Activity);

	// Check milestones after points change
	void CheckMilestones();

	// Load/Save
	void LoadData();
	void SaveData();

	// Handle rank change
	void OnRankChanged(EUWTrustRank OldRank, EUWTrustRank NewRank);

	// Save timer
	FTimerHandle AutoSaveTimerHandle;
};
