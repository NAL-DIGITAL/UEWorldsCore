// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Social/UWSocialTypes.h"
#include "UWInstanceTypes.generated.h"

// Instance privacy type (like VRChat)
UENUM(BlueprintType)
enum class EUWInstancePrivacy : uint8
{
	Public,         // Anyone can join
	FriendsPlus,    // Friends of friends can join
	FriendsOnly,    // Only friends of owner can join
	InvitePlus,     // Invited users can invite others
	InviteOnly,     // Only directly invited users can join
	Group,          // Only group members can join
	Private         // Owner only (for testing/building)
};

// Instance status
UENUM(BlueprintType)
enum class EUWInstanceStatus : uint8
{
	Creating,       // Being created
	Active,         // Running and joinable
	Full,           // At capacity
	Closing,        // Shutting down
	Closed          // Inactive
};

// Instance region
UENUM(BlueprintType)
enum class EUWInstanceRegion : uint8
{
	Auto,           // Best region
	USWest,
	USEast,
	Europe,
	Asia,
	Australia,
	SouthAmerica
};

// Instance info
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWInstanceInfo
{
	GENERATED_BODY()

	// Instance ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString InstanceID;

	// World ID this instance is for
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString WorldID;

	// World name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString WorldName;

	// Instance privacy
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	EUWInstancePrivacy Privacy = EUWInstancePrivacy::Public;

	// Instance status
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	EUWInstanceStatus Status = EUWInstanceStatus::Active;

	// Region
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	EUWInstanceRegion Region = EUWInstanceRegion::Auto;

	// Instance owner (creator)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FUWPlayerProfile Owner;

	// Current players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	TArray<FUWPlayerProfile> Players;

	// Current player count
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	int32 PlayerCount = 0;

	// Max players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	int32 MaxPlayers = 32;

	// Server address
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString ServerAddress;

	// Created time
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FDateTime CreatedAt;

	// Group ID (for group instances)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString GroupID;

	// Is age-restricted
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	bool bAgeRestricted = false;

	// Custom instance name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString CustomName;

	// Instance tags
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	TArray<FString> Tags;

	FUWInstanceInfo() : CreatedAt(FDateTime::Now()) {}
};

// Instance creation parameters
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWInstanceCreateParams
{
	GENERATED_BODY()

	// World ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString WorldID;

	// Privacy setting
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	EUWInstancePrivacy Privacy = EUWInstancePrivacy::Public;

	// Region preference
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	EUWInstanceRegion Region = EUWInstanceRegion::Auto;

	// Max players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	int32 MaxPlayers = 32;

	// Group ID (for group instances)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString GroupID;

	// Age restricted
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	bool bAgeRestricted = false;

	// Custom name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString CustomName;
};

// Instance invite
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWInstanceInvite
{
	GENERATED_BODY()

	// Invite ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString InviteID;

	// Instance info
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FUWInstanceInfo Instance;

	// Inviter
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FUWPlayerProfile Inviter;

	// Sent time
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FDateTime SentAt;

	// Expires
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FDateTime ExpiresAt;

	// Message
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString Message;

	FUWInstanceInvite() : SentAt(FDateTime::Now()), ExpiresAt(FDateTime::Now() + FTimespan::FromHours(1)) {}
};

// Instance search filter
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWInstanceSearchFilter
{
	GENERATED_BODY()

	// World ID (empty = all worlds)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	FString WorldID;

	// Region filter
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	EUWInstanceRegion Region = EUWInstanceRegion::Auto;

	// Privacy filter (empty = all)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	TArray<EUWInstancePrivacy> PrivacyFilter;

	// Exclude full instances
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	bool bExcludeFull = true;

	// Exclude age-restricted
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	bool bExcludeAgeRestricted = true;

	// Only show friends
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	bool bFriendsOnly = false;

	// Minimum players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	int32 MinPlayers = 0;

	// Maximum players
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Instance")
	int32 MaxPlayers = 999;
};

// Join result
UENUM(BlueprintType)
enum class EUWInstanceJoinResult : uint8
{
	Success,
	InstanceFull,
	PrivacyDenied,
	NotInvited,
	Banned,
	AgeRestricted,
	TrustTooLow,
	ServerError,
	NotFound
};
