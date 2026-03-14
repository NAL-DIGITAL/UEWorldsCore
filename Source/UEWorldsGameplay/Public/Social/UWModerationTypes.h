// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWModerationTypes.generated.h"

/** Type of moderation action */
UENUM(BlueprintType)
enum class EUWModerationAction : uint8
{
	Warn       UMETA(DisplayName = "Warning"),
	Mute       UMETA(DisplayName = "Mute"),
	Kick       UMETA(DisplayName = "Kick"),
	Ban        UMETA(DisplayName = "Ban"),
	Restrict   UMETA(DisplayName = "Restrict"),
	Unmute     UMETA(DisplayName = "Unmute"),
	Unban      UMETA(DisplayName = "Unban")
};

/** Severity level of a report */
UENUM(BlueprintType)
enum class EUWReportSeverity : uint8
{
	Low        UMETA(DisplayName = "Low"),
	Medium     UMETA(DisplayName = "Medium"),
	High       UMETA(DisplayName = "High"),
	Critical   UMETA(DisplayName = "Critical")
};

/** Category of player report */
UENUM(BlueprintType)
enum class EUWReportCategory : uint8
{
	Harassment     UMETA(DisplayName = "Harassment"),
	Cheating       UMETA(DisplayName = "Cheating"),
	Spam           UMETA(DisplayName = "Spam"),
	InappropriateName UMETA(DisplayName = "Inappropriate Name"),
	Griefing       UMETA(DisplayName = "Griefing"),
	HateSpeech     UMETA(DisplayName = "Hate Speech"),
	Exploitation   UMETA(DisplayName = "Exploitation"),
	Other          UMETA(DisplayName = "Other")
};

/** Current moderation status of a player */
UENUM(BlueprintType)
enum class EUWModerationStatus : uint8
{
	Clear      UMETA(DisplayName = "Clear"),
	Warned     UMETA(DisplayName = "Warned"),
	Muted      UMETA(DisplayName = "Muted"),
	Restricted UMETA(DisplayName = "Restricted"),
	Banned     UMETA(DisplayName = "Banned")
};

/**
 * A player report submitted for moderation.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPlayerReport
{
	GENERATED_BODY()

	/** Unique report ID */
	UPROPERTY(BlueprintReadOnly, Category = "UW Moderation")
	FString ReportID;

	/** Player being reported */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	FString ReportedPlayerID;

	/** Player who filed the report */
	UPROPERTY(BlueprintReadOnly, Category = "UW Moderation")
	FString ReporterPlayerID;

	/** Category of the report */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	EUWReportCategory Category = EUWReportCategory::Other;

	/** Severity level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	EUWReportSeverity Severity = EUWReportSeverity::Low;

	/** Description of the incident */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	FString Description;

	/** When the report was filed */
	UPROPERTY(BlueprintReadOnly, Category = "UW Moderation")
	FDateTime Timestamp;

	/** World/level where the incident occurred */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	FString WorldID;

	/** Tags for additional context */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	FGameplayTagContainer ReportTags;
};

/**
 * A moderation action applied to a player.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWModerationEntry
{
	GENERATED_BODY()

	/** Unique entry ID */
	UPROPERTY(BlueprintReadOnly, Category = "UW Moderation")
	FString EntryID;

	/** Player the action was taken against */
	UPROPERTY(BlueprintReadOnly, Category = "UW Moderation")
	FString PlayerID;

	/** Action taken */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	EUWModerationAction Action = EUWModerationAction::Warn;

	/** Reason for the action */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	FString Reason;

	/** Duration in seconds (0 = permanent) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation", meta = (ClampMin = "0"))
	int32 DurationSeconds = 0;

	/** When the action was applied */
	UPROPERTY(BlueprintReadOnly, Category = "UW Moderation")
	FDateTime AppliedAt;

	/** When the action expires (if applicable) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Moderation")
	FDateTime ExpiresAt;

	/** Moderator who applied the action */
	UPROPERTY(BlueprintReadOnly, Category = "UW Moderation")
	FString ModeratorID;

	/** Whether this entry is currently active */
	UPROPERTY(BlueprintReadOnly, Category = "UW Moderation")
	bool bActive = true;
};

/**
 * Chat filter configuration for profanity/content filtering.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWChatFilterConfig
{
	GENERATED_BODY()

	/** Whether chat filtering is enabled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	bool bEnabled = true;

	/** Replace filtered words with asterisks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	bool bCensorWithAsterisks = true;

	/** Block the entire message if it contains filtered content */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	bool bBlockMessage = false;

	/** Log filtered messages for moderation review */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	bool bLogFiltered = true;

	/** Custom words to filter (in addition to built-in list) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	TArray<FString> CustomFilterWords;

	/** Words to whitelist (override built-in filter) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Moderation")
	TArray<FString> WhitelistedWords;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnReportSubmitted, const FUWPlayerReport&, Report);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnModerationAction, const FUWModerationEntry&, Entry);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnPlayerModerationStatusChanged, const FString&, PlayerID, EUWModerationStatus, NewStatus);
