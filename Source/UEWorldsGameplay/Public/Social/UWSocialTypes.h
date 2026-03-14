// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWSocialTypes.generated.h"

/** Relationship between two players */
UENUM(BlueprintType)
enum class EUWSocialRelationship : uint8
{
	None       UMETA(DisplayName = "None"),
	Friend     UMETA(DisplayName = "Friend"),
	Blocked    UMETA(DisplayName = "Blocked"),
	Muted      UMETA(DisplayName = "Muted"),
	Pending    UMETA(DisplayName = "Pending Request")
};

/** Online status of a player */
UENUM(BlueprintType)
enum class EUWOnlineStatus : uint8
{
	Offline    UMETA(DisplayName = "Offline"),
	Online     UMETA(DisplayName = "Online"),
	Away       UMETA(DisplayName = "Away"),
	Busy       UMETA(DisplayName = "Busy"),
	Invisible  UMETA(DisplayName = "Invisible")
};

/** Privacy level for social features */
UENUM(BlueprintType)
enum class EUWPrivacyLevel : uint8
{
	Public     UMETA(DisplayName = "Public"),
	Friends    UMETA(DisplayName = "Friends Only"),
	Private    UMETA(DisplayName = "Private")
};

/**
 * Represents a player in the social system.
 * Lightweight struct used for friend lists, presence, etc.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWSocialPlayer
{
	GENERATED_BODY()

	/** Unique player ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FString PlayerID;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FString DisplayName;

	/** Current online status */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	EUWOnlineStatus OnlineStatus = EUWOnlineStatus::Offline;

	/** Current activity/status message */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FString StatusMessage;

	/** Relationship to the local player */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	EUWSocialRelationship Relationship = EUWSocialRelationship::None;

	/** World/level the player is currently in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FString CurrentWorldID;

	/** Tags associated with this player (roles, badges, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FGameplayTagContainer SocialTags;
};

/**
 * A friend request or social action notification.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWSocialNotification
{
	GENERATED_BODY()

	/** Unique notification ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FString NotificationID;

	/** Player who originated the notification */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FUWSocialPlayer FromPlayer;

	/** Notification message */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FText Message;

	/** When the notification was created */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FDateTime Timestamp;

	/** Whether this notification has been read */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	bool bRead = false;
};

/**
 * Player profile for identity across systems (instances, world ownership, etc.)
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPlayerProfile
{
	GENERATED_BODY()

	/** Unique player ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FString PlayerID;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FString DisplayName;

	/** Avatar thumbnail URL */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	FString AvatarURL;

	/** Trust level (from UWTrustTracker) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Social")
	int32 TrustLevel = 0;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnFriendRequestReceived, const FUWSocialPlayer&, FromPlayer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnFriendAdded, const FUWSocialPlayer&, NewFriend);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnFriendRemoved, const FString&, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnRelationshipChanged, const FString&, PlayerID, EUWSocialRelationship, NewRelationship);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnPlayerStatusChanged, const FString&, PlayerID, EUWOnlineStatus, NewStatus);
