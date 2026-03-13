// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWModerationTypes.generated.h"

// Trust rank (like VRChat)
UENUM(BlueprintType)
enum class EUWTrustRank : uint8
{
	Visitor,        // New user
	NewUser,        // Played a bit
	User,           // Regular user
	Known,          // Established user
	Trusted,        // Highly trusted
	Veteran,        // Long-time trusted user
	Developer       // Special developer rank
};

// Report reason
UENUM(BlueprintType)
enum class EUWReportReason : uint8
{
	Harassment,
	HateSpeech,
	InappropriateContent,
	Spam,
	Cheating,
	Impersonation,
	Scam,
	Underage,
	Botting,
	Griefing,
	Other
};

// Report status
UENUM(BlueprintType)
enum class EUWReportStatus : uint8
{
	Pending,
	Reviewing,
	Resolved,
	Dismissed,
	ActionTaken
};

// Punishment type
UENUM(BlueprintType)
enum class EUWPunishmentType : uint8
{
	Warning,
	Mute,
	Kick,
	TempBan,
	PermaBan,
	TrustReduction,
	ContentRemoval
};

// Content safety level
UENUM(BlueprintType)
enum class EUWContentSafetyLevel : uint8
{
	AllAges,        // Appropriate for all
	Teen,           // 13+
	Mature,         // 18+
	Restricted      // Requires verification
};

// Trust data for a player
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWTrustData
{
	GENERATED_BODY()

	// Player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString PlayerID;

	// Current trust rank
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWTrustRank TrustRank = EUWTrustRank::Visitor;

	// Trust points (0-1000)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	int32 TrustPoints = 0;

	// Total playtime in hours
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	float TotalPlaytimeHours = 0.0f;

	// Account age in days
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	int32 AccountAgeDays = 0;

	// Worlds visited
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	int32 WorldsVisited = 0;

	// Friends count
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	int32 FriendsCount = 0;

	// Positive interactions (upvotes, thanks)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	int32 PositiveInteractions = 0;

	// Reports against this player
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	int32 ReportsAgainst = 0;

	// Punishments received
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	int32 PunishmentsReceived = 0;

	// Content created (worlds, items)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	int32 ContentCreated = 0;

	// Is verified (email, phone, etc.)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	bool bIsVerified = false;

	// Is supporter/subscriber
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	bool bIsSupporter = false;

	// Custom trust tags (special badges)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FGameplayTagContainer TrustTags;

	// Last trust update
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FDateTime LastUpdated;

	FUWTrustData() : LastUpdated(FDateTime::Now()) {}
};

// Report
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWReport
{
	GENERATED_BODY()

	// Report ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString ReportID;

	// Reporter player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString ReporterID;

	// Reported player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString ReportedID;

	// Report reason
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWReportReason Reason = EUWReportReason::Other;

	// Additional description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString Description;

	// World where incident occurred
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString WorldID;

	// Evidence (screenshot URLs, message IDs)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	TArray<FString> Evidence;

	// Status
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWReportStatus Status = EUWReportStatus::Pending;

	// Timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FDateTime Timestamp;

	// Moderator notes
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString ModeratorNotes;

	// Action taken
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWPunishmentType ActionTaken = EUWPunishmentType::Warning;

	FUWReport() : Timestamp(FDateTime::Now()) {}
};

// Punishment record
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPunishment
{
	GENERATED_BODY()

	// Punishment ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString PunishmentID;

	// Player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString PlayerID;

	// Type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWPunishmentType Type = EUWPunishmentType::Warning;

	// Reason
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString Reason;

	// Related report
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString RelatedReportID;

	// Issued by (moderator ID)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString IssuedBy;

	// Issued timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FDateTime IssuedAt;

	// Expires (for temp bans/mutes)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FDateTime ExpiresAt;

	// Is active
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	bool bIsActive = true;

	// Appeal status
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString AppealStatus;

	FUWPunishment() : IssuedAt(FDateTime::Now()), ExpiresAt(FDateTime::MaxValue()) {}
};

// Safety settings
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWSafetySettings
{
	GENERATED_BODY()

	// Minimum trust to see avatars
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWTrustRank MinTrustForAvatars = EUWTrustRank::Visitor;

	// Minimum trust to see custom content
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWTrustRank MinTrustForCustomContent = EUWTrustRank::Visitor;

	// Minimum trust to hear voice
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWTrustRank MinTrustForVoice = EUWTrustRank::Visitor;

	// Minimum trust to receive messages
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWTrustRank MinTrustForMessages = EUWTrustRank::Visitor;

	// Content safety level preference
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWContentSafetyLevel ContentSafetyLevel = EUWContentSafetyLevel::Teen;

	// Auto-hide users below trust
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	bool bAutoHideLowTrust = false;

	// Personal space bubble size (0 = off)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	float PersonalSpaceBubble = 0.0f;

	// Block untrusted friend requests
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	bool bBlockUntrustedFriendRequests = false;
};

// World moderation settings
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWWorldModerationSettings
{
	GENERATED_BODY()

	// World ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString WorldID;

	// Minimum trust to enter
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWTrustRank MinTrustToEnter = EUWTrustRank::Visitor;

	// Content rating
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	EUWContentSafetyLevel ContentRating = EUWContentSafetyLevel::AllAges;

	// Allow custom avatars
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	bool bAllowCustomAvatars = true;

	// Allow voice chat
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	bool bAllowVoiceChat = true;

	// Moderator player IDs
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	TArray<FString> Moderators;

	// Banned players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	TArray<FString> BannedPlayers;

	// Word filter enabled
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	bool bEnableWordFilter = true;

	// Custom banned words
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	TArray<FString> CustomBannedWords;
};

// Feedback/kudos
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPlayerFeedback
{
	GENERATED_BODY()

	// From player
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString FromPlayerID;

	// To player
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FString ToPlayerID;

	// Is positive (kudos) or negative
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	bool bIsPositive = true;

	// Category (helpful, friendly, creative, etc.)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FName FeedbackCategory;

	// Timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Moderation")
	FDateTime Timestamp;

	FUWPlayerFeedback() : Timestamp(FDateTime::Now()) {}
};
