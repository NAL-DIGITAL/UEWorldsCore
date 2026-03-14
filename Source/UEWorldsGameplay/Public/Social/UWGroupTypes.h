// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Social/UWSocialTypes.h"
#include "UWGroupTypes.generated.h"

/** Role within a group */
UENUM(BlueprintType)
enum class EUWGroupRole : uint8
{
	Member     UMETA(DisplayName = "Member"),
	Officer    UMETA(DisplayName = "Officer"),
	Leader     UMETA(DisplayName = "Leader")
};

/** How a group is formed */
UENUM(BlueprintType)
enum class EUWGroupType : uint8
{
	Party      UMETA(DisplayName = "Party"),
	Guild      UMETA(DisplayName = "Guild"),
	Raid       UMETA(DisplayName = "Raid"),
	Custom     UMETA(DisplayName = "Custom")
};

/** Join policy for a group */
UENUM(BlueprintType)
enum class EUWGroupJoinPolicy : uint8
{
	Open       UMETA(DisplayName = "Open"),
	Invite     UMETA(DisplayName = "Invite Only"),
	Request    UMETA(DisplayName = "Request to Join"),
	Closed     UMETA(DisplayName = "Closed")
};

/**
 * A member within a group, with role metadata.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWGroupMember
{
	GENERATED_BODY()

	/** Player info */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Group")
	FUWSocialPlayer Player;

	/** Role within the group */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Group")
	EUWGroupRole Role = EUWGroupRole::Member;

	/** When the member joined */
	UPROPERTY(BlueprintReadOnly, Category = "UW Group")
	FDateTime JoinedAt;
};

/**
 * A social group (party, guild, raid, etc.).
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWGroup
{
	GENERATED_BODY()

	/** Unique group ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Group")
	FString GroupID;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Group")
	FString GroupName;

	/** Group type */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Group")
	EUWGroupType GroupType = EUWGroupType::Party;

	/** Join policy */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Group")
	EUWGroupJoinPolicy JoinPolicy = EUWGroupJoinPolicy::Invite;

	/** Current members */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Group")
	TArray<FUWGroupMember> Members;

	/** Maximum group size */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Group", meta = (ClampMin = "2"))
	int32 MaxMembers = 4;

	/** Tags associated with the group */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Group")
	FGameplayTagContainer GroupTags;

	/** Leader player ID shortcut */
	UPROPERTY(BlueprintReadOnly, Category = "UW Group")
	FString LeaderID;
};

/** Invite to join a group */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWGroupInvite
{
	GENERATED_BODY()

	/** The group being invited to */
	UPROPERTY(BlueprintReadOnly, Category = "UW Group")
	FString GroupID;

	/** Group name */
	UPROPERTY(BlueprintReadOnly, Category = "UW Group")
	FString GroupName;

	/** Player who sent the invite */
	UPROPERTY(BlueprintReadOnly, Category = "UW Group")
	FUWSocialPlayer InvitedBy;

	/** When the invite was sent */
	UPROPERTY(BlueprintReadOnly, Category = "UW Group")
	FDateTime SentAt;

	/** When the invite expires */
	UPROPERTY(BlueprintReadOnly, Category = "UW Group")
	FDateTime ExpiresAt;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnGroupInviteReceived, const FUWGroupInvite&, Invite);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnGroupMemberJoined, const FUWGroupMember&, Member);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnGroupMemberLeft, const FString&, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnGroupRoleChanged, const FString&, PlayerID, EUWGroupRole, NewRole);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnGroupDisbanded, const FString&, GroupID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnGroupUpdated, const FUWGroup&, Group);
