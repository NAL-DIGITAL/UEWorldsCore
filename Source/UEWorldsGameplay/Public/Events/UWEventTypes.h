// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWEventTypes.generated.h"

// World event scheduling type (different from Social EUWEventType which is for social gatherings)
UENUM(BlueprintType)
enum class EUWWorldEventType : uint8
{
	OneTime,        // Single occurrence event
	Daily,          // Repeats daily
	Weekly,         // Repeats weekly
	Weekend,        // Every weekend
	Seasonal,       // Seasonal event (holiday, etc.)
	Special         // Special limited-time event
};

// World event status (different from Social EUWEventStatus)
UENUM(BlueprintType)
enum class EUWWorldEventStatus : uint8
{
	Scheduled,      // Not yet started
	Active,         // Currently running
	Ending,         // Ending soon (last hour)
	Ended,          // Event has ended
	Cancelled       // Event was cancelled
};

// Challenge type
UENUM(BlueprintType)
enum class EUWChallengeType : uint8
{
	VisitWorld,         // Visit specific world
	PlayTime,           // Spend time in world
	CollectItems,       // Collect X items
	Score,              // Achieve score
	Interact,           // Interact with objects
	Social,             // Meet/interact with players
	Complete,           // Complete objectives
	Create,             // Create content
	Win,                // Win a game
	Participate,        // Just participate
	Custom              // Custom challenge logic
};

// Challenge progress
UENUM(BlueprintType)
enum class EUWChallengeProgress : uint8
{
	NotStarted,
	InProgress,
	Completed,
	Failed,
	Expired
};

// Reward type
UENUM(BlueprintType)
enum class EUWRewardType : uint8
{
	Currency,           // In-game currency
	Item,               // Inventory item
	Cosmetic,           // Cosmetic item (avatar, accessory)
	Badge,              // Achievement badge
	Title,              // Display title
	TrustPoints,        // Trust rank points
	ExperienceBoost,    // XP multiplier
	Exclusive,          // Exclusive unlock
	Custom              // Custom reward
};

// Event challenge definition
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventChallenge
{
	GENERATED_BODY()

	// Unique challenge ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FName ChallengeID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FText DisplayName;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FText Description;

	// Challenge type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	EUWChallengeType Type = EUWChallengeType::Participate;

	// Target world (if applicable)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FString TargetWorldID;

	// Target amount (collect X, score Y, etc.)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 TargetAmount = 1;

	// Time limit in minutes (0 = no limit)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 TimeLimitMinutes = 0;

	// Required tags
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FGameplayTagContainer RequiredTags;

	// Reward for completing
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 RewardPoints = 10;

	// Order in event
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 Order = 0;

	// Is optional
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	bool bOptional = false;
};

// Player's progress on a challenge
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWChallengeProgressData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FName ChallengeID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	EUWChallengeProgress Status = EUWChallengeProgress::NotStarted;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 CurrentProgress = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 TargetProgress = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FDateTime StartedAt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FDateTime CompletedAt;

	// Progress as percentage (0-1)
	float GetProgressPercent() const
	{
		if (TargetProgress <= 0) return 1.0f;
		return FMath::Clamp((float)CurrentProgress / (float)TargetProgress, 0.0f, 1.0f);
	}
};

// Event reward definition
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventReward
{
	GENERATED_BODY()

	// Reward ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FName RewardID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FText DisplayName;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FText Description;

	// Reward type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	EUWRewardType Type = EUWRewardType::Currency;

	// Amount (for currency, points, etc.)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 Amount = 0;

	// Item/asset reference
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FString AssetReference;

	// Icon
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	TSoftObjectPtr<UTexture2D> Icon;

	// Rarity for display
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 Rarity = 1; // 1-5

	// Points required to claim
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 RequiredPoints = 0;
};

// Event tier/milestone
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventTier
{
	GENERATED_BODY()

	// Tier number (1, 2, 3, etc.)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 TierNumber = 1;

	// Points required for this tier
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 RequiredPoints = 0;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FText DisplayName;

	// Rewards for reaching this tier
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	TArray<FUWEventReward> Rewards;
};

// Event definition
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventDefinition
{
	GENERATED_BODY()

	// Unique event ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FString EventID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FText DisplayName;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FText Description;

	// Event type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	EUWWorldEventType Type = EUWWorldEventType::OneTime;

	// Start time (UTC)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FDateTime StartTime;

	// End time (UTC)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FDateTime EndTime;

	// Featured world IDs
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	TArray<FString> FeaturedWorldIDs;

	// Event banner image
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	TSoftObjectPtr<UTexture2D> BannerImage;

	// Event icon
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	TSoftObjectPtr<UTexture2D> Icon;

	// Color theme
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FLinearColor ThemeColor = FLinearColor(0.2f, 0.6f, 1.0f);

	// Challenges
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	TArray<FUWEventChallenge> Challenges;

	// Reward tiers
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	TArray<FUWEventTier> RewardTiers;

	// Tags
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FGameplayTagContainer EventTags;

	// Minimum trust rank to participate
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 MinTrustRank = 0;

	// Max participants (0 = unlimited)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 MaxParticipants = 0;

	// Is community event (player-created)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	bool bCommunityEvent = false;

	// Creator player ID (for community events)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FString CreatorPlayerID;

	// Get current status
	EUWWorldEventStatus GetStatus() const
	{
		FDateTime Now = FDateTime::UtcNow();
		if (Now < StartTime) return EUWWorldEventStatus::Scheduled;
		if (Now > EndTime) return EUWWorldEventStatus::Ended;
		if ((EndTime - Now).GetTotalHours() < 1.0) return EUWWorldEventStatus::Ending;
		return EUWWorldEventStatus::Active;
	}

	// Get time until start
	FTimespan GetTimeUntilStart() const
	{
		return StartTime - FDateTime::UtcNow();
	}

	// Get time remaining
	FTimespan GetTimeRemaining() const
	{
		return EndTime - FDateTime::UtcNow();
	}
};

// Player's event participation data
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventParticipation
{
	GENERATED_BODY()

	// Event ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FString EventID;

	// Player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FString PlayerID;

	// Joined time
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	FDateTime JoinedAt;

	// Total points earned
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 TotalPoints = 0;

	// Current tier reached
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	int32 CurrentTier = 0;

	// Challenge progress
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	TMap<FName, FUWChallengeProgressData> ChallengeProgress;

	// Claimed rewards
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	TArray<FName> ClaimedRewards;

	// Time spent in event (minutes)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Events")
	float TimeSpentMinutes = 0.0f;

	FUWEventParticipation() : JoinedAt(FDateTime::Now()) {}
};

// Leaderboard entry
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventLeaderboardEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 Rank = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	FString PlayerID;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	FString PlayerName;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 Score = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 TierReached = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 ChallengesCompleted = 0;
};

// Event summary for UI
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventSummary
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	FString EventID;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	EUWWorldEventType Type = EUWWorldEventType::OneTime;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	EUWWorldEventStatus Status = EUWWorldEventStatus::Scheduled;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	FLinearColor ThemeColor = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	FTimespan TimeRemaining;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 ParticipantCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	int32 ChallengeCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	bool bIsParticipating = false;

	UPROPERTY(BlueprintReadOnly, Category = "Events")
	float PlayerProgress = 0.0f; // 0-1
};
