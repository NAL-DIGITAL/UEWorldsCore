// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWSocialTypes.h"
#include "UWGroupTypes.generated.h"

// Group/club membership role
UENUM(BlueprintType)
enum class EUWGroupRole : uint8
{
	Member,
	Moderator,
	Admin,
	Owner
};

// Group type
UENUM(BlueprintType)
enum class EUWGroupType : uint8
{
	Public,         // Anyone can join
	RequestOnly,    // Must request to join
	InviteOnly,     // Must be invited
	Private         // Hidden from search
};

// Group member info
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWGroupMember
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FUWPlayerProfile Profile;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	EUWGroupRole Role = EUWGroupRole::Member;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FDateTime JoinedAt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FString CustomTitle;

	FUWGroupMember() : JoinedAt(FDateTime::Now()) {}
};

// Group info
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWGroupInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FString GroupID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FString GroupName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	TSoftObjectPtr<UTexture2D> Banner;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	EUWGroupType GroupType = EUWGroupType::Public;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	int32 MemberCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	int32 MaxMembers = 1000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	TArray<FString> Tags;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FDateTime CreatedAt;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FUWPlayerProfile Owner;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	bool bIsVerified = false;

	FUWGroupInfo() : CreatedAt(FDateTime::Now()) {}
};

// Group join request
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWGroupJoinRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FString RequestID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FUWPlayerProfile Requester;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FString Message;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	FDateTime RequestedAt;

	FUWGroupJoinRequest() : RequestedAt(FDateTime::Now()) {}
};

// Event type
UENUM(BlueprintType)
enum class EUWEventType : uint8
{
	Meetup,         // Social gathering
	Party,          // Party/celebration
	Game,           // Game event
	Tournament,     // Competitive
	Workshop,       // Educational
	Performance,    // Show/concert
	Custom
};

// Event status
UENUM(BlueprintType)
enum class EUWEventStatus : uint8
{
	Scheduled,
	Live,
	Ended,
	Cancelled
};

// Event info
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString EventID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString EventName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	TSoftObjectPtr<UTexture2D> Thumbnail;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	EUWEventType EventType = EUWEventType::Meetup;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	EUWEventStatus Status = EUWEventStatus::Scheduled;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FDateTime StartTime;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FDateTime EndTime;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString WorldID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString WorldName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString InstanceID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FUWPlayerProfile Host;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString GroupID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	int32 AttendeeCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	int32 MaxAttendees = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	bool bIsPublic = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	TArray<FString> Tags;

	FUWEventInfo() : StartTime(FDateTime::Now()), EndTime(FDateTime::Now() + FTimespan::FromHours(2)) {}
};

// Event RSVP
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventRSVP
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString EventID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FUWPlayerProfile Player;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	bool bIsGoing = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FDateTime RSVPTime;

	FUWEventRSVP() : RSVPTime(FDateTime::Now()) {}
};

// Wrapper for TArray<FUWGroupMember> to use in TMap
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWGroupMemberArray
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Group")
	TArray<FUWGroupMember> Members;
};

// Wrapper for TArray<FUWEventRSVP> to use in TMap
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWEventRSVPArray
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	TArray<FUWEventRSVP> RSVPs;
};
