// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWGroupSubsystem.h"
#include "UEWorldsGameplay.h"
#include "Engine/GameInstance.h"

UUWGroupSubsystem* UUWGroupSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UGameInstance* GI = World->GetGameInstance();
	if (!GI)
	{
		return nullptr;
	}

	return GI->GetSubsystem<UUWGroupSubsystem>();
}

void UUWGroupSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWSocial, Log, TEXT("UWGroupSubsystem initialized"));
}

void UUWGroupSubsystem::Deinitialize()
{
	Groups.Empty();
	PendingInvites.Empty();
	Super::Deinitialize();
}

// ========================================================================
// Group Lifecycle
// ========================================================================

FString UUWGroupSubsystem::CreateGroup(const FString& GroupName, EUWGroupType GroupType, int32 MaxMembers)
{
	FUWGroup NewGroup;
	NewGroup.GroupID = GenerateGroupID();
	NewGroup.GroupName = GroupName;
	NewGroup.GroupType = GroupType;
	NewGroup.MaxMembers = FMath::Max(MaxMembers, 2);
	NewGroup.JoinPolicy = EUWGroupJoinPolicy::Invite;
	NewGroup.LeaderID = LocalPlayerID;

	// Add the creator as leader
	FUWGroupMember LeaderMember;
	LeaderMember.Player.PlayerID = LocalPlayerID;
	LeaderMember.Role = EUWGroupRole::Leader;
	LeaderMember.JoinedAt = FDateTime::UtcNow();
	NewGroup.Members.Add(LeaderMember);

	Groups.Add(NewGroup.GroupID, NewGroup);

	UE_LOG(LogUWSocial, Log, TEXT("Created group '%s' (ID: %s, Type: %d)"), *GroupName, *NewGroup.GroupID, static_cast<int32>(GroupType));
	OnGroupUpdated.Broadcast(NewGroup);

	return NewGroup.GroupID;
}

bool UUWGroupSubsystem::DisbandGroup(const FString& GroupID)
{
	FUWGroup* Group = Groups.Find(GroupID);
	if (!Group)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Cannot disband group %s: not found"), *GroupID);
		return false;
	}

	if (Group->LeaderID != LocalPlayerID)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Cannot disband group %s: not the leader"), *GroupID);
		return false;
	}

	Groups.Remove(GroupID);
	UE_LOG(LogUWSocial, Log, TEXT("Disbanded group %s"), *GroupID);
	OnGroupDisbanded.Broadcast(GroupID);

	return true;
}

bool UUWGroupSubsystem::LeaveGroup(const FString& GroupID)
{
	FUWGroup* Group = Groups.Find(GroupID);
	if (!Group)
	{
		return false;
	}

	const int32 MemberIndex = Group->Members.IndexOfByPredicate([this](const FUWGroupMember& M)
	{
		return M.Player.PlayerID == LocalPlayerID;
	});

	if (MemberIndex == INDEX_NONE)
	{
		return false;
	}

	Group->Members.RemoveAt(MemberIndex);

	// If leader left and members remain, promote the first officer or first member
	if (Group->LeaderID == LocalPlayerID && Group->Members.Num() > 0)
	{
		// Find an officer first
		FUWGroupMember* NewLeader = Group->Members.FindByPredicate([](const FUWGroupMember& M)
		{
			return M.Role == EUWGroupRole::Officer;
		});

		if (!NewLeader)
		{
			NewLeader = &Group->Members[0];
		}

		NewLeader->Role = EUWGroupRole::Leader;
		Group->LeaderID = NewLeader->Player.PlayerID;
		OnGroupRoleChanged.Broadcast(NewLeader->Player.PlayerID, EUWGroupRole::Leader);
	}

	OnGroupMemberLeft.Broadcast(LocalPlayerID);

	// Disband if empty
	if (Group->Members.Num() == 0)
	{
		const FString ID = GroupID;
		Groups.Remove(GroupID);
		OnGroupDisbanded.Broadcast(ID);
	}
	else
	{
		OnGroupUpdated.Broadcast(*Group);
	}

	return true;
}

// ========================================================================
// Invites
// ========================================================================

bool UUWGroupSubsystem::InvitePlayer(const FString& GroupID, const FString& PlayerID)
{
	const FUWGroup* Group = Groups.Find(GroupID);
	if (!Group)
	{
		return false;
	}

	if (!HasManagementPermission(GroupID))
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Cannot invite to group %s: insufficient permissions"), *GroupID);
		return false;
	}

	if (Group->Members.Num() >= Group->MaxMembers)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Cannot invite to group %s: group is full"), *GroupID);
		return false;
	}

	// Check if already a member
	for (const FUWGroupMember& Member : Group->Members)
	{
		if (Member.Player.PlayerID == PlayerID)
		{
			return false;
		}
	}

	UE_LOG(LogUWSocial, Log, TEXT("Sent group invite to %s for group %s"), *PlayerID, *GroupID);
	return true;
}

bool UUWGroupSubsystem::AcceptInvite(const FString& GroupID)
{
	const int32 InviteIndex = PendingInvites.IndexOfByPredicate([&GroupID](const FUWGroupInvite& Inv)
	{
		return Inv.GroupID == GroupID;
	});

	if (InviteIndex == INDEX_NONE)
	{
		return false;
	}

	FUWGroup* Group = Groups.Find(GroupID);
	if (!Group)
	{
		PendingInvites.RemoveAt(InviteIndex);
		return false;
	}

	if (Group->Members.Num() >= Group->MaxMembers)
	{
		PendingInvites.RemoveAt(InviteIndex);
		return false;
	}

	FUWGroupMember NewMember;
	NewMember.Player.PlayerID = LocalPlayerID;
	NewMember.Role = EUWGroupRole::Member;
	NewMember.JoinedAt = FDateTime::UtcNow();
	Group->Members.Add(NewMember);

	PendingInvites.RemoveAt(InviteIndex);

	OnGroupMemberJoined.Broadcast(NewMember);
	OnGroupUpdated.Broadcast(*Group);

	return true;
}

bool UUWGroupSubsystem::DeclineInvite(const FString& GroupID)
{
	const int32 InviteIndex = PendingInvites.IndexOfByPredicate([&GroupID](const FUWGroupInvite& Inv)
	{
		return Inv.GroupID == GroupID;
	});

	if (InviteIndex == INDEX_NONE)
	{
		return false;
	}

	PendingInvites.RemoveAt(InviteIndex);
	return true;
}

TArray<FUWGroupInvite> UUWGroupSubsystem::GetPendingInvites() const
{
	return PendingInvites;
}

// ========================================================================
// Membership Management
// ========================================================================

bool UUWGroupSubsystem::KickMember(const FString& GroupID, const FString& PlayerID)
{
	FUWGroup* Group = Groups.Find(GroupID);
	if (!Group)
	{
		return false;
	}

	if (!HasManagementPermission(GroupID))
	{
		return false;
	}

	// Cannot kick the leader
	if (PlayerID == Group->LeaderID)
	{
		return false;
	}

	const int32 MemberIndex = Group->Members.IndexOfByPredicate([&PlayerID](const FUWGroupMember& M)
	{
		return M.Player.PlayerID == PlayerID;
	});

	if (MemberIndex == INDEX_NONE)
	{
		return false;
	}

	Group->Members.RemoveAt(MemberIndex);
	OnGroupMemberLeft.Broadcast(PlayerID);
	OnGroupUpdated.Broadcast(*Group);

	return true;
}

bool UUWGroupSubsystem::PromoteMember(const FString& GroupID, const FString& PlayerID, EUWGroupRole NewRole)
{
	FUWGroup* Group = Groups.Find(GroupID);
	if (!Group)
	{
		return false;
	}

	// Only leader can promote
	if (Group->LeaderID != LocalPlayerID)
	{
		return false;
	}

	FUWGroupMember* Member = Group->Members.FindByPredicate([&PlayerID](const FUWGroupMember& M)
	{
		return M.Player.PlayerID == PlayerID;
	});

	if (!Member)
	{
		return false;
	}

	Member->Role = NewRole;
	OnGroupRoleChanged.Broadcast(PlayerID, NewRole);
	OnGroupUpdated.Broadcast(*Group);

	return true;
}

bool UUWGroupSubsystem::TransferLeadership(const FString& GroupID, const FString& NewLeaderID)
{
	FUWGroup* Group = Groups.Find(GroupID);
	if (!Group)
	{
		return false;
	}

	if (Group->LeaderID != LocalPlayerID)
	{
		return false;
	}

	// Find the new leader
	FUWGroupMember* NewLeader = Group->Members.FindByPredicate([&NewLeaderID](const FUWGroupMember& M)
	{
		return M.Player.PlayerID == NewLeaderID;
	});

	if (!NewLeader)
	{
		return false;
	}

	// Demote current leader to officer
	FUWGroupMember* OldLeader = Group->Members.FindByPredicate([this](const FUWGroupMember& M)
	{
		return M.Player.PlayerID == LocalPlayerID;
	});

	if (OldLeader)
	{
		OldLeader->Role = EUWGroupRole::Officer;
	}

	NewLeader->Role = EUWGroupRole::Leader;
	Group->LeaderID = NewLeaderID;

	OnGroupRoleChanged.Broadcast(LocalPlayerID, EUWGroupRole::Officer);
	OnGroupRoleChanged.Broadcast(NewLeaderID, EUWGroupRole::Leader);
	OnGroupUpdated.Broadcast(*Group);

	return true;
}

// ========================================================================
// Queries
// ========================================================================

bool UUWGroupSubsystem::GetGroup(const FString& GroupID, FUWGroup& OutGroup) const
{
	const FUWGroup* Group = Groups.Find(GroupID);
	if (!Group)
	{
		return false;
	}

	OutGroup = *Group;
	return true;
}

TArray<FUWGroup> UUWGroupSubsystem::GetMyGroups() const
{
	TArray<FUWGroup> Result;
	for (const auto& Pair : Groups)
	{
		for (const FUWGroupMember& Member : Pair.Value.Members)
		{
			if (Member.Player.PlayerID == LocalPlayerID)
			{
				Result.Add(Pair.Value);
				break;
			}
		}
	}
	return Result;
}

bool UUWGroupSubsystem::IsInGroup() const
{
	return GetMyGroups().Num() > 0;
}

bool UUWGroupSubsystem::GetCurrentParty(FUWGroup& OutParty) const
{
	for (const auto& Pair : Groups)
	{
		if (Pair.Value.GroupType != EUWGroupType::Party)
		{
			continue;
		}

		for (const FUWGroupMember& Member : Pair.Value.Members)
		{
			if (Member.Player.PlayerID == LocalPlayerID)
			{
				OutParty = Pair.Value;
				return true;
			}
		}
	}
	return false;
}

int32 UUWGroupSubsystem::GetMemberCount(const FString& GroupID) const
{
	const FUWGroup* Group = Groups.Find(GroupID);
	return Group ? Group->Members.Num() : 0;
}

// ========================================================================
// Settings
// ========================================================================

bool UUWGroupSubsystem::SetGroupJoinPolicy(const FString& GroupID, EUWGroupJoinPolicy Policy)
{
	FUWGroup* Group = Groups.Find(GroupID);
	if (!Group || !HasManagementPermission(GroupID))
	{
		return false;
	}

	Group->JoinPolicy = Policy;
	OnGroupUpdated.Broadcast(*Group);
	return true;
}

bool UUWGroupSubsystem::SetGroupMaxMembers(const FString& GroupID, int32 NewMax)
{
	FUWGroup* Group = Groups.Find(GroupID);
	if (!Group || !HasManagementPermission(GroupID))
	{
		return false;
	}

	Group->MaxMembers = FMath::Max(NewMax, Group->Members.Num());
	OnGroupUpdated.Broadcast(*Group);
	return true;
}

// ========================================================================
// Internal
// ========================================================================

FString UUWGroupSubsystem::GenerateGroupID() const
{
	return FGuid::NewGuid().ToString(EGuidFormats::Short);
}

EUWGroupRole UUWGroupSubsystem::GetLocalPlayerRole(const FString& GroupID) const
{
	const FUWGroup* Group = Groups.Find(GroupID);
	if (!Group)
	{
		return EUWGroupRole::Member;
	}

	for (const FUWGroupMember& Member : Group->Members)
	{
		if (Member.Player.PlayerID == LocalPlayerID)
		{
			return Member.Role;
		}
	}

	return EUWGroupRole::Member;
}

bool UUWGroupSubsystem::HasManagementPermission(const FString& GroupID) const
{
	const EUWGroupRole Role = GetLocalPlayerRole(GroupID);
	return Role == EUWGroupRole::Leader || Role == EUWGroupRole::Officer;
}
