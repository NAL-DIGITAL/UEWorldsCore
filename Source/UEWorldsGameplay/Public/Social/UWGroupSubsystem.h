// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Social/UWGroupTypes.h"
#include "UWGroupSubsystem.generated.h"

/**
 * UWGroupSubsystem - Manages social groups (parties, guilds, raids).
 * Handles group creation, invites, membership, role management, and dissolution.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWGroupSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Get subsystem from world context */
	UFUNCTION(BlueprintPure, Category = "UW Social|Group", meta = (WorldContext = "WorldContextObject"))
	static UUWGroupSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Group Lifecycle ==========

	/** Create a new group */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	FString CreateGroup(const FString& GroupName, EUWGroupType GroupType, int32 MaxMembers = 4);

	/** Disband a group (leader only) */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool DisbandGroup(const FString& GroupID);

	/** Leave the current group */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool LeaveGroup(const FString& GroupID);

	// ========== Invites ==========

	/** Invite a player to a group */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool InvitePlayer(const FString& GroupID, const FString& PlayerID);

	/** Accept a group invite */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool AcceptInvite(const FString& GroupID);

	/** Decline a group invite */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool DeclineInvite(const FString& GroupID);

	/** Get all pending invites for the local player */
	UFUNCTION(BlueprintPure, Category = "UW Social|Group")
	TArray<FUWGroupInvite> GetPendingInvites() const;

	// ========== Membership Management ==========

	/** Kick a member from the group (leader/officer only) */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool KickMember(const FString& GroupID, const FString& PlayerID);

	/** Promote a member to a new role */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool PromoteMember(const FString& GroupID, const FString& PlayerID, EUWGroupRole NewRole);

	/** Transfer group leadership to another member */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool TransferLeadership(const FString& GroupID, const FString& NewLeaderID);

	// ========== Queries ==========

	/** Get group data by ID */
	UFUNCTION(BlueprintPure, Category = "UW Social|Group")
	bool GetGroup(const FString& GroupID, FUWGroup& OutGroup) const;

	/** Get all groups the local player is in */
	UFUNCTION(BlueprintPure, Category = "UW Social|Group")
	TArray<FUWGroup> GetMyGroups() const;

	/** Check if the local player is in any group */
	UFUNCTION(BlueprintPure, Category = "UW Social|Group")
	bool IsInGroup() const;

	/** Get the local player's current party (first Party-type group) */
	UFUNCTION(BlueprintPure, Category = "UW Social|Group")
	bool GetCurrentParty(FUWGroup& OutParty) const;

	/** Get member count for a group */
	UFUNCTION(BlueprintPure, Category = "UW Social|Group")
	int32 GetMemberCount(const FString& GroupID) const;

	// ========== Settings ==========

	/** Update join policy for a group */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool SetGroupJoinPolicy(const FString& GroupID, EUWGroupJoinPolicy Policy);

	/** Update max members for a group */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Group")
	bool SetGroupMaxMembers(const FString& GroupID, int32 NewMax);

	// ========== Events ==========

	/** Fired when a group invite is received */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Group|Events")
	FUWOnGroupInviteReceived OnGroupInviteReceived;

	/** Fired when a member joins a group */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Group|Events")
	FUWOnGroupMemberJoined OnGroupMemberJoined;

	/** Fired when a member leaves a group */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Group|Events")
	FUWOnGroupMemberLeft OnGroupMemberLeft;

	/** Fired when a member's role changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Group|Events")
	FUWOnGroupRoleChanged OnGroupRoleChanged;

	/** Fired when a group is disbanded */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Group|Events")
	FUWOnGroupDisbanded OnGroupDisbanded;

	/** Fired when group data is updated */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Group|Events")
	FUWOnGroupUpdated OnGroupUpdated;

protected:
	/** All known groups indexed by ID */
	UPROPERTY()
	TMap<FString, FUWGroup> Groups;

	/** Pending invites for the local player */
	UPROPERTY()
	TArray<FUWGroupInvite> PendingInvites;

	/** Local player ID (cached) */
	FString LocalPlayerID;

	/** Generate a unique group ID */
	FString GenerateGroupID() const;

	/** Get the local player's role in a group */
	EUWGroupRole GetLocalPlayerRole(const FString& GroupID) const;

	/** Check if local player has at least officer role */
	bool HasManagementPermission(const FString& GroupID) const;
};
