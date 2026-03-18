// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWNPCGroupSubsystem.h"

DECLARE_STATS_GROUP(TEXT("UWNPCGroup"), STATGROUP_UWNPCGroup, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("UWNPCGroup::Tick"), STAT_UWNPCGroupTick, STATGROUP_UWNPCGroup);

void UUWNPCGroupSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UUWNPCGroupSubsystem::Deinitialize()
{
	Groups.Empty();
	NPCToGroup.Empty();
	NPCRoles.Empty();
	NPCActors.Empty();
	Super::Deinitialize();
}

void UUWNPCGroupSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWNPCGroupTick);
	CleanDeadMembers();
	UpdateFormations(DeltaTime);
}

TStatId UUWNPCGroupSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWNPCGroupSubsystem, STATGROUP_UWNPCGroup);
}

bool UUWNPCGroupSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

FUWGroupHandle UUWNPCGroupSubsystem::CreateGroup(
	const FUWNPCHandle& LeaderHandle,
	EUWGroupStrategy Strategy,
	const FGameplayTagContainer& GroupTags,
	EUWFormationType Formation)
{
	FUWGroupHandle Handle;
	Handle.GroupID = NextGroupID++;

	FUWNPCGroup& Group = Groups.Add(Handle.GroupID);
	Group.GroupHandle = Handle;
	Group.Strategy = Strategy;
	Group.LeaderHandle = LeaderHandle;
	Group.FormationType = Formation;
	Group.GroupTags = GroupTags;

	if (LeaderHandle.IsValid())
	{
		Group.Members.Add(LeaderHandle);
		NPCToGroup.Add(LeaderHandle, Handle);
	}

	return Handle;
}

bool UUWNPCGroupSubsystem::JoinGroup(const FUWNPCHandle& NPCHandle, const FUWGroupHandle& GroupHandle)
{
	FUWNPCGroup* Group = Groups.Find(GroupHandle.GroupID);
	if (!Group)
	{
		return false;
	}

	if (Group->Members.Num() >= 50) // MaxGroupSize hard cap
	{
		return false;
	}

	// Already in this group
	if (Group->GetMemberIndex(NPCHandle) != INDEX_NONE)
	{
		return true;
	}

	// Leave any existing group first
	if (NPCToGroup.Contains(NPCHandle))
	{
		LeaveGroup(NPCHandle);
	}

	Group->Members.Add(NPCHandle);
	NPCToGroup.Add(NPCHandle, GroupHandle);
	return true;
}

void UUWNPCGroupSubsystem::LeaveGroup(const FUWNPCHandle& NPCHandle)
{
	const FUWGroupHandle* GroupHandlePtr = NPCToGroup.Find(NPCHandle);
	if (!GroupHandlePtr)
	{
		return;
	}

	FUWGroupHandle GroupHandle = *GroupHandlePtr;
	NPCToGroup.Remove(NPCHandle);
	NPCRoles.Remove(NPCHandle);

	FUWNPCGroup* Group = Groups.Find(GroupHandle.GroupID);
	if (!Group)
	{
		return;
	}

	Group->Members.RemoveSingle(NPCHandle);

	// If leader left, try to promote or disband
	if (Group->LeaderHandle == NPCHandle)
	{
		Group->LeaderHandle = FUWNPCHandle();
		if (Group->Members.Num() > 0 && Group->Strategy == EUWGroupStrategy::Leader)
		{
			TryPromoteNewLeader(*Group);
		}
	}

	// Disband empty groups
	if (Group->Members.Num() == 0)
	{
		Groups.Remove(GroupHandle.GroupID);
	}
}

void UUWNPCGroupSubsystem::DisbandGroup(const FUWGroupHandle& GroupHandle)
{
	FUWNPCGroup* Group = Groups.Find(GroupHandle.GroupID);
	if (!Group)
	{
		return;
	}

	// Remove all members from lookup maps
	for (const FUWNPCHandle& Member : Group->Members)
	{
		NPCToGroup.Remove(Member);
		NPCRoles.Remove(Member);
	}

	Groups.Remove(GroupHandle.GroupID);
}

TArray<FUWGroupHandle> UUWNPCGroupSubsystem::FindGroupsNearby(
	const FVector& Location,
	float Radius,
	const FGameplayTagContainer& RequiredTags) const
{
	TArray<FUWGroupHandle> Result;
	const float RadiusSq = Radius * Radius;

	for (const auto& Pair : Groups)
	{
		const FUWNPCGroup& Group = Pair.Value;

		// Check tag match
		if (RequiredTags.Num() > 0 && !Group.GroupTags.HasAll(RequiredTags))
		{
			continue;
		}

		// Check distance to any member
		bool bInRange = false;
		for (const FUWNPCHandle& Member : Group.Members)
		{
			const FVector MemberLoc = GetNPCLocation(Member);
			if (FVector::DistSquared(Location, MemberLoc) <= RadiusSq)
			{
				bInRange = true;
				break;
			}
		}

		if (bInRange)
		{
			Result.Add(Group.GroupHandle);
		}
	}

	return Result;
}

const FUWNPCGroup* UUWNPCGroupSubsystem::GetGroup(const FUWGroupHandle& GroupHandle) const
{
	return Groups.Find(GroupHandle.GroupID);
}

FUWGroupHandle UUWNPCGroupSubsystem::GetNPCGroup(const FUWNPCHandle& NPCHandle) const
{
	const FUWGroupHandle* Found = NPCToGroup.Find(NPCHandle);
	return Found ? *Found : FUWGroupHandle();
}

void UUWNPCGroupSubsystem::AssignRole(const FUWNPCHandle& NPCHandle, EUWTacticalRole Role)
{
	NPCRoles.Add(NPCHandle, Role);
}

EUWTacticalRole UUWNPCGroupSubsystem::GetAssignedRole(const FUWNPCHandle& NPCHandle) const
{
	const EUWTacticalRole* Found = NPCRoles.Find(NPCHandle);
	return Found ? *Found : EUWTacticalRole::None;
}

void UUWNPCGroupSubsystem::SetGroupState(const FUWGroupHandle& GroupHandle, EUWGroupState NewState)
{
	FUWNPCGroup* Group = Groups.Find(GroupHandle.GroupID);
	if (Group)
	{
		Group->GroupState = NewState;
	}
}

void UUWNPCGroupSubsystem::ReportThreat(
	const FUWGroupHandle& GroupHandle,
	const FUWNPCHandle& ThreatHandle,
	const FVector& Location)
{
	FUWNPCGroup* Group = Groups.Find(GroupHandle.GroupID);
	if (Group)
	{
		Group->SharedThreatBoard.Add(ThreatHandle, Location);
	}
}

FVector UUWNPCGroupSubsystem::GetNPCLocation(const FUWNPCHandle& NPCHandle) const
{
	const TWeakObjectPtr<AActor>* ActorPtr = NPCActors.Find(NPCHandle);
	if (ActorPtr && ActorPtr->IsValid())
	{
		return ActorPtr->Get()->GetActorLocation();
	}
	return FVector::ZeroVector;
}

void UUWNPCGroupSubsystem::RegisterNPCActor(const FUWNPCHandle& NPCHandle, AActor* Actor)
{
	if (Actor)
	{
		NPCActors.Add(NPCHandle, Actor);
	}
}

void UUWNPCGroupSubsystem::UnregisterNPCActor(const FUWNPCHandle& NPCHandle)
{
	NPCActors.Remove(NPCHandle);
}

void UUWNPCGroupSubsystem::UpdateFormations(float DeltaTime)
{
	// Formation offsets are consumed by AI controllers / steering —
	// this method just ensures group centers and formation data stay current.
	// Individual NPC movement is handled by their own movement systems.
}

void UUWNPCGroupSubsystem::CleanDeadMembers()
{
	TArray<int32> EmptyGroups;

	for (auto& Pair : Groups)
	{
		FUWNPCGroup& Group = Pair.Value;

		// Remove members whose actors are no longer valid
		for (int32 i = Group.Members.Num() - 1; i >= 0; --i)
		{
			const FUWNPCHandle& Member = Group.Members[i];
			const TWeakObjectPtr<AActor>* ActorPtr = NPCActors.Find(Member);
			if (ActorPtr && !ActorPtr->IsValid())
			{
				NPCToGroup.Remove(Member);
				NPCRoles.Remove(Member);
				NPCActors.Remove(Member);
				Group.Members.RemoveAt(i);

				// Leader died — try to promote
				if (Group.LeaderHandle == Member)
				{
					Group.LeaderHandle = FUWNPCHandle();
					if (Group.Strategy == EUWGroupStrategy::Leader)
					{
						TryPromoteNewLeader(Group);
					}
				}
			}
		}

		if (Group.Members.Num() == 0)
		{
			EmptyGroups.Add(Pair.Key);
		}
	}

	for (int32 ID : EmptyGroups)
	{
		Groups.Remove(ID);
	}
}

void UUWNPCGroupSubsystem::TryPromoteNewLeader(FUWNPCGroup& Group)
{
	// Simple promotion: first remaining member becomes leader.
	// In a full implementation, SwarmConfig.bLeaderEligible would be checked.
	if (Group.Members.Num() > 0)
	{
		Group.LeaderHandle = Group.Members[0];
	}
}

FVector UUWNPCGroupSubsystem::CalculateFormationOffset(const FUWNPCGroup& Group, int32 MemberIndex) const
{
	constexpr float Spacing = 200.0f;

	switch (Group.FormationType)
	{
	case EUWFormationType::Line:
		return FVector(0.0f, static_cast<float>(MemberIndex) * Spacing, 0.0f);

	case EUWFormationType::Wedge:
	{
		const float Side = (MemberIndex % 2 == 0) ? 1.0f : -1.0f;
		const float Row = FMath::CeilToFloat(static_cast<float>(MemberIndex) / 2.0f);
		return FVector(-Row * Spacing, Side * Row * Spacing * 0.5f, 0.0f);
	}

	case EUWFormationType::Circle:
	{
		const int32 Count = FMath::Max(Group.Members.Num(), 1);
		const float Angle = (2.0f * UE_PI * static_cast<float>(MemberIndex)) / static_cast<float>(Count);
		return FVector(FMath::Cos(Angle) * Spacing, FMath::Sin(Angle) * Spacing, 0.0f);
	}

	case EUWFormationType::Flock:
	case EUWFormationType::None:
	default:
		return FVector::ZeroVector;
	}
}
