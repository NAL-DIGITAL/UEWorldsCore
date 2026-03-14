// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWSocialTypes.generated.h"

// Player online status
UENUM(BlueprintType)
enum class EUWOnlineStatus : uint8
{
	Offline,
	Online,
	Away,
	Busy,
	DoNotDisturb,
	Invisible
};

// Friend request status
UENUM(BlueprintType)
enum class EUWFriendRequestStatus : uint8
{
	Pending,
	Accepted,
	Declined,
	Blocked
};

// Relationship type between players
UENUM(BlueprintType)
enum class EUWRelationshipType : uint8
{
	None,
	FriendRequestSent,
	FriendRequestReceived,
	Friend,
	BestFriend,
	Blocked
};

// Privacy settings
UENUM(BlueprintType)
enum class EUWPrivacySetting : uint8
{
	Everyone,
	FriendsOnly,
	BestFriendsOnly,
	Nobody
};

// Player profile info
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPlayerProfile
{
	GENERATED_BODY()

	// Unique player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString PlayerID;

	// Display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString DisplayName;

	// Bio/status message
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString Bio;

	// Avatar thumbnail URL
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString AvatarURL;

	// Current online status
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	EUWOnlineStatus OnlineStatus = EUWOnlineStatus::Offline;

	// Current world/level ID (if online)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString CurrentWorldID;

	// Current world name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString CurrentWorldName;

	// Account creation date
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FDateTime CreatedAt;

	// Last online time
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FDateTime LastOnline;

	// Trust level (0-100)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	int32 TrustLevel = 0;

	// Profile tags (badges, achievements, etc.)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FGameplayTagContainer ProfileTags;

	FUWPlayerProfile() : CreatedAt(FDateTime::Now()), LastOnline(FDateTime::Now()) {}
};

// Friend data
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWFriendData
{
	GENERATED_BODY()

	// Friend's profile
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FUWPlayerProfile Profile;

	// Relationship type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	EUWRelationshipType Relationship = EUWRelationshipType::None;

	// Friendship since
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FDateTime FriendsSince;

	// Custom nickname for this friend
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString Nickname;

	// Notes about this friend
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString Notes;

	// Is favorite
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	bool bIsFavorite = false;

	FUWFriendData() : FriendsSince(FDateTime::Now()) {}
};

// Friend request
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWFriendRequest
{
	GENERATED_BODY()

	// Request ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString RequestID;

	// Sender profile
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FUWPlayerProfile Sender;

	// Request message
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString Message;

	// Request status
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	EUWFriendRequestStatus Status = EUWFriendRequestStatus::Pending;

	// Request timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FDateTime RequestedAt;

	FUWFriendRequest() : RequestedAt(FDateTime::Now()) {}
};

// Privacy settings structure
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPrivacySettings
{
	GENERATED_BODY()

	// Who can send friend requests
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Privacy")
	EUWPrivacySetting FriendRequests = EUWPrivacySetting::Everyone;

	// Who can send messages
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Privacy")
	EUWPrivacySetting Messages = EUWPrivacySetting::Everyone;

	// Who can see online status
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Privacy")
	EUWPrivacySetting OnlineStatus = EUWPrivacySetting::Everyone;

	// Who can see current world
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Privacy")
	EUWPrivacySetting CurrentWorld = EUWPrivacySetting::FriendsOnly;

	// Who can join your instance
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Privacy")
	EUWPrivacySetting JoinInstance = EUWPrivacySetting::FriendsOnly;

	// Who can invite to instances
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Privacy")
	EUWPrivacySetting InstanceInvites = EUWPrivacySetting::FriendsOnly;

	// Who can see your avatar
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Privacy")
	EUWPrivacySetting ShowAvatar = EUWPrivacySetting::Everyone;
};

// Block info
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWBlockedPlayer
{
	GENERATED_BODY()

	// Blocked player's ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString PlayerID;

	// Display name at time of block
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString DisplayName;

	// Reason for block
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString Reason;

	// Block timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FDateTime BlockedAt;

	FUWBlockedPlayer() : BlockedAt(FDateTime::Now()) {}
};

// Party member
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPartyMember
{
	GENERATED_BODY()

	// Member profile
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FUWPlayerProfile Profile;

	// Is party leader
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	bool bIsLeader = false;

	// Joined party time
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FDateTime JoinedAt;

	FUWPartyMember() : JoinedAt(FDateTime::Now()) {}
};

// Party data
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWPartyData
{
	GENERATED_BODY()

	// Party ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString PartyID;

	// Party members
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	TArray<FUWPartyMember> Members;

	// Max party size
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	int32 MaxSize = 8;

	// Is party public
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	bool bIsPublic = false;
};

// Invite types
UENUM(BlueprintType)
enum class EUWInviteType : uint8
{
	Party,
	World,
	Instance,
	Event,
	Group
};

// Invite data
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWInvite
{
	GENERATED_BODY()

	// Invite ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString InviteID;

	// Invite type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	EUWInviteType InviteType = EUWInviteType::World;

	// Sender
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FUWPlayerProfile Sender;

	// Target ID (world, party, etc.)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString TargetID;

	// Target name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString TargetName;

	// Message
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FString Message;

	// Expiration time
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FDateTime ExpiresAt;

	// Sent time
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Social")
	FDateTime SentAt;

	FUWInvite() : ExpiresAt(FDateTime::Now() + FTimespan::FromMinutes(30)), SentAt(FDateTime::Now()) {}
};
