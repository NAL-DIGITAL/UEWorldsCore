// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWNotificationTypes.generated.h"

/** Channel that a notification belongs to, determines routing and default presentation. */
UENUM(BlueprintType)
enum class EUWNotificationChannel : uint8
{
	Kill         UMETA(DisplayName = "Kill"),
	Achievement  UMETA(DisplayName = "Achievement"),
	System       UMETA(DisplayName = "System"),
	Match        UMETA(DisplayName = "Match"),
	Economy      UMETA(DisplayName = "Economy"),
	Quest        UMETA(DisplayName = "Quest"),
	Social       UMETA(DisplayName = "Social"),
	World        UMETA(DisplayName = "World"),
	Custom       UMETA(DisplayName = "Custom")
};

/** Priority level that affects ordering and visual emphasis. */
UENUM(BlueprintType)
enum class EUWNotificationPriority : uint8
{
	Low       UMETA(DisplayName = "Low"),
	Normal    UMETA(DisplayName = "Normal"),
	High      UMETA(DisplayName = "High"),
	Critical  UMETA(DisplayName = "Critical")
};

/** How the notification should be displayed on screen. */
UENUM(BlueprintType)
enum class EUWNotificationDisplay : uint8
{
	Toast         UMETA(DisplayName = "Toast"),
	Banner        UMETA(DisplayName = "Banner"),
	CenterScreen  UMETA(DisplayName = "Center Screen"),
	KillFeed      UMETA(DisplayName = "Kill Feed"),
	Passive       UMETA(DisplayName = "Passive")
};

/**
 * A single notification instance carrying all data needed for display and routing.
 */
USTRUCT(BlueprintType)
struct UWCOMMONUI_API FUWNotification
{
	GENERATED_BODY()

	/** Unique identifier for this notification */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	FGuid NotificationID;

	/** Channel this notification belongs to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	EUWNotificationChannel Channel = EUWNotificationChannel::System;

	/** Priority level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	EUWNotificationPriority Priority = EUWNotificationPriority::Normal;

	/** How this notification should be displayed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	EUWNotificationDisplay DisplayMode = EUWNotificationDisplay::Toast;

	/** Short title text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	FText Title;

	/** Full message body */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	FText Message;

	/** Optional icon texture */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	TSoftObjectPtr<UTexture2D> Icon;

	/** Gameplay tags related to this notification for filtering/matching */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	FGameplayTagContainer RelatedTags;

	/** Player who caused this notification (empty if system-generated) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	FUniqueNetIdRepl InstigatorPlayerID;

	/** Player who should see this notification (empty = broadcast to all) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	FUniqueNetIdRepl TargetPlayerID;

	/** Duration in seconds to display. 0 = use channel default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications", meta = (ClampMin = "0.0"))
	float Duration = 0.0f;

	/** When the notification was created */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	FDateTime Timestamp;

	/** Arbitrary key-value data for custom rendering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications")
	TMap<FName, FString> CustomData;

	FUWNotification()
		: NotificationID(FGuid::NewGuid())
		, Timestamp(FDateTime::Now())
	{
	}
};

/**
 * Per-channel configuration controlling default behavior and stacking limits.
 */
USTRUCT(BlueprintType)
struct UWCOMMONUI_API FUWNotificationChannelConfig
{
	GENERATED_BODY()

	/** Which channel this config applies to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications|Config")
	EUWNotificationChannel Channel = EUWNotificationChannel::System;

	/** Default display duration in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications|Config", meta = (ClampMin = "0.1"))
	float DefaultDuration = 3.0f;

	/** Maximum number of notifications visible simultaneously on this channel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications|Config", meta = (ClampMin = "1"))
	int32 MaxStackCount = 3;

	/** Default display mode for this channel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications|Config")
	EUWNotificationDisplay DefaultDisplayMode = EUWNotificationDisplay::Toast;

	/** Whether this channel is enabled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications|Config")
	bool bEnabled = true;

	/** Default priority for notifications on this channel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Notifications|Config")
	EUWNotificationPriority DefaultPriority = EUWNotificationPriority::Normal;
};
