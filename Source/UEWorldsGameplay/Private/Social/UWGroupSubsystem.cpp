// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWGroupSubsystem.h"
#include "Social/UWSocialSubsystem.h"
#include "Metaverse/UWInstanceSubsystem.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UUWGroupSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LoadData();

	// Check events every minute
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			EventCheckTimer,
			this,
			&UUWGroupSubsystem::CheckEventStartTimes,
			60.0f,
			true
		);
	}
}

void UUWGroupSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(EventCheckTimer);
	}

	SaveData();
	Super::Deinitialize();
}

bool UUWGroupSubsystem::GetGroup(const FString& GroupID, FUWGroupInfo& OutGroup) const
{
	if (const FUWGroupInfo* Group = GroupCache.Find(GroupID))
	{
		OutGroup = *Group;
		return true;
	}

	// Check my groups
	for (const FUWGroupInfo& Group : MyGroups)
	{
		if (Group.GroupID == GroupID)
		{
			OutGroup = Group;
			return true;
		}
	}

	return false;
}

TArray<FUWGroupInfo> UUWGroupSubsystem::SearchGroups(const FString& Query, int32 MaxResults) const
{
	TArray<FUWGroupInfo> Results;

	// Search cached groups
	for (const auto& Pair : GroupCache)
	{
		if (Pair.Value.GroupName.Contains(Query, ESearchCase::IgnoreCase) ||
			Pair.Value.Description.Contains(Query, ESearchCase::IgnoreCase))
		{
			Results.Add(Pair.Value);
			if (Results.Num() >= MaxResults)
			{
				break;
			}
		}
	}

	// TODO: Search server

	return Results;
}

TArray<FUWGroupInfo> UUWGroupSubsystem::GetFeaturedGroups() const
{
	TArray<FUWGroupInfo> Featured;

	for (const auto& Pair : GroupCache)
	{
		if (Pair.Value.bIsVerified)
		{
			Featured.Add(Pair.Value);
		}
	}

	return Featured;
}

bool UUWGroupSubsystem::CreateGroup(const FString& Name, const FString& Description, EUWGroupType Type)
{
	FUWGroupInfo NewGroup;
	NewGroup.GroupID = FGuid::NewGuid().ToString();
	NewGroup.GroupName = Name;
	NewGroup.Description = Description;
	NewGroup.GroupType = Type;
	NewGroup.CreatedAt = FDateTime::Now();
	NewGroup.MemberCount = 1;

	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		NewGroup.Owner = SocialSubsystem->GetLocalProfile();
	}

	// Add to my groups as owner
	MyGroups.Add(NewGroup);
	MyGroupRoles.Add(NewGroup.GroupID, EUWGroupRole::Owner);
	GroupCache.Add(NewGroup.GroupID, NewGroup);

	OnGroupJoined.Broadcast(NewGroup);
	SaveData();

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::JoinGroup(const FString& GroupID)
{
	FUWGroupInfo Group;
	if (!GetGroup(GroupID, Group))
	{
		return false;
	}

	if (IsMemberOfGroup(GroupID))
	{
		return false;
	}

	if (Group.GroupType != EUWGroupType::Public)
	{
		return false;
	}

	if (Group.MemberCount >= Group.MaxMembers)
	{
		return false;
	}

	// Add to my groups
	MyGroups.Add(Group);
	MyGroupRoles.Add(GroupID, EUWGroupRole::Member);

	OnGroupJoined.Broadcast(Group);
	SaveData();

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::RequestJoinGroup(const FString& GroupID, const FString& Message)
{
	FUWGroupInfo Group;
	if (!GetGroup(GroupID, Group))
	{
		return false;
	}

	if (IsMemberOfGroup(GroupID))
	{
		return false;
	}

	if (Group.GroupType != EUWGroupType::RequestOnly)
	{
		return false;
	}

	// TODO: Send request to server
	return true;
}

bool UUWGroupSubsystem::LeaveGroup(const FString& GroupID)
{
	if (!IsMemberOfGroup(GroupID))
	{
		return false;
	}

	// Can't leave if owner (must transfer or delete)
	if (GetMyRoleInGroup(GroupID) == EUWGroupRole::Owner)
	{
		return false;
	}

	MyGroups.RemoveAll([&GroupID](const FUWGroupInfo& G) {
		return G.GroupID == GroupID;
	});
	MyGroupRoles.Remove(GroupID);

	OnGroupLeft.Broadcast(GroupID);
	SaveData();

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::IsMemberOfGroup(const FString& GroupID) const
{
	return MyGroupRoles.Contains(GroupID);
}

EUWGroupRole UUWGroupSubsystem::GetMyRoleInGroup(const FString& GroupID) const
{
	if (const EUWGroupRole* Role = MyGroupRoles.Find(GroupID))
	{
		return *Role;
	}
	return EUWGroupRole::Member;
}

TArray<FUWGroupMember> UUWGroupSubsystem::GetGroupMembers(const FString& GroupID) const
{
	if (const FUWGroupMemberArray* MemberArray = GroupMembersCache.Find(GroupID))
	{
		return MemberArray->Members;
	}
	return TArray<FUWGroupMember>();
}

bool UUWGroupSubsystem::InviteToGroup(const FString& GroupID, const FString& PlayerID)
{
	EUWGroupRole MyRole = GetMyRoleInGroup(GroupID);
	if (MyRole < EUWGroupRole::Admin)
	{
		return false;
	}

	// TODO: Send invite to server
	return true;
}

bool UUWGroupSubsystem::KickFromGroup(const FString& GroupID, const FString& PlayerID)
{
	EUWGroupRole MyRole = GetMyRoleInGroup(GroupID);
	if (MyRole < EUWGroupRole::Moderator)
	{
		return false;
	}

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::BanFromGroup(const FString& GroupID, const FString& PlayerID)
{
	EUWGroupRole MyRole = GetMyRoleInGroup(GroupID);
	if (MyRole < EUWGroupRole::Moderator)
	{
		return false;
	}

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::SetMemberRole(const FString& GroupID, const FString& PlayerID, EUWGroupRole Role)
{
	EUWGroupRole MyRole = GetMyRoleInGroup(GroupID);
	if (MyRole < EUWGroupRole::Admin)
	{
		return false;
	}

	// Can't set role higher than own
	if (Role > MyRole)
	{
		return false;
	}

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::AcceptJoinRequest(const FString& GroupID, const FString& RequestID)
{
	EUWGroupRole MyRole = GetMyRoleInGroup(GroupID);
	if (MyRole < EUWGroupRole::Moderator)
	{
		return false;
	}

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::DeclineJoinRequest(const FString& GroupID, const FString& RequestID)
{
	EUWGroupRole MyRole = GetMyRoleInGroup(GroupID);
	if (MyRole < EUWGroupRole::Moderator)
	{
		return false;
	}

	// TODO: Send to server
	return true;
}

TArray<FUWGroupJoinRequest> UUWGroupSubsystem::GetPendingJoinRequests(const FString& GroupID) const
{
	// TODO: Fetch from server
	return TArray<FUWGroupJoinRequest>();
}

bool UUWGroupSubsystem::UpdateGroupInfo(const FUWGroupInfo& GroupInfo)
{
	EUWGroupRole MyRole = GetMyRoleInGroup(GroupInfo.GroupID);
	if (MyRole < EUWGroupRole::Admin)
	{
		return false;
	}

	GroupCache.Add(GroupInfo.GroupID, GroupInfo);

	// Update in my groups
	for (FUWGroupInfo& Group : MyGroups)
	{
		if (Group.GroupID == GroupInfo.GroupID)
		{
			Group = GroupInfo;
			break;
		}
	}

	OnGroupUpdated.Broadcast(GroupInfo);

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::DeleteGroup(const FString& GroupID)
{
	if (GetMyRoleInGroup(GroupID) != EUWGroupRole::Owner)
	{
		return false;
	}

	MyGroups.RemoveAll([&GroupID](const FUWGroupInfo& G) {
		return G.GroupID == GroupID;
	});
	MyGroupRoles.Remove(GroupID);
	GroupCache.Remove(GroupID);

	OnGroupLeft.Broadcast(GroupID);
	SaveData();

	// TODO: Send to server
	return true;
}

TArray<FUWEventInfo> UUWGroupSubsystem::GetUpcomingEvents() const
{
	TArray<FUWEventInfo> Upcoming;
	FDateTime Now = FDateTime::Now();

	for (const auto& Pair : EventCache)
	{
		if (Pair.Value.StartTime > Now && Pair.Value.Status == EUWEventStatus::Scheduled)
		{
			Upcoming.Add(Pair.Value);
		}
	}

	// Sort by start time
	Upcoming.Sort([](const FUWEventInfo& A, const FUWEventInfo& B) {
		return A.StartTime < B.StartTime;
	});

	return Upcoming;
}

TArray<FUWEventInfo> UUWGroupSubsystem::GetGroupEvents(const FString& GroupID) const
{
	TArray<FUWEventInfo> GroupEvents;

	for (const auto& Pair : EventCache)
	{
		if (Pair.Value.GroupID == GroupID)
		{
			GroupEvents.Add(Pair.Value);
		}
	}

	return GroupEvents;
}

TArray<FUWEventInfo> UUWGroupSubsystem::GetMyEvents() const
{
	TArray<FUWEventInfo> MyEvents;

	for (const FString& EventID : MyEventRSVPs)
	{
		if (const FUWEventInfo* Event = EventCache.Find(EventID))
		{
			MyEvents.Add(*Event);
		}
	}

	return MyEvents;
}

bool UUWGroupSubsystem::GetEvent(const FString& EventID, FUWEventInfo& OutEvent) const
{
	if (const FUWEventInfo* Event = EventCache.Find(EventID))
	{
		OutEvent = *Event;
		return true;
	}
	return false;
}

TArray<FUWEventInfo> UUWGroupSubsystem::SearchEvents(const FString& Query, int32 MaxResults) const
{
	TArray<FUWEventInfo> Results;

	for (const auto& Pair : EventCache)
	{
		if (Pair.Value.EventName.Contains(Query, ESearchCase::IgnoreCase) ||
			Pair.Value.Description.Contains(Query, ESearchCase::IgnoreCase))
		{
			Results.Add(Pair.Value);
			if (Results.Num() >= MaxResults)
			{
				break;
			}
		}
	}

	return Results;
}

bool UUWGroupSubsystem::CreateEvent(const FUWEventInfo& EventInfo)
{
	FUWEventInfo NewEvent = EventInfo;
	NewEvent.EventID = FGuid::NewGuid().ToString();
	NewEvent.Status = EUWEventStatus::Scheduled;
	NewEvent.AttendeeCount = 1;

	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		NewEvent.Host = SocialSubsystem->GetLocalProfile();
	}

	EventCache.Add(NewEvent.EventID, NewEvent);
	MyEventRSVPs.AddUnique(NewEvent.EventID);

	OnEventCreated.Broadcast(NewEvent);
	SaveData();

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::UpdateEvent(const FUWEventInfo& EventInfo)
{
	FUWEventInfo* ExistingEvent = EventCache.Find(EventInfo.EventID);
	if (!ExistingEvent)
	{
		return false;
	}

	// Check if host
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (ExistingEvent->Host.PlayerID != SocialSubsystem->GetLocalProfile().PlayerID)
		{
			return false;
		}
	}

	*ExistingEvent = EventInfo;
	OnEventUpdated.Broadcast(EventInfo);

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::CancelEvent(const FString& EventID)
{
	FUWEventInfo* Event = EventCache.Find(EventID);
	if (!Event)
	{
		return false;
	}

	// Check if host
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (Event->Host.PlayerID != SocialSubsystem->GetLocalProfile().PlayerID)
		{
			return false;
		}
	}

	Event->Status = EUWEventStatus::Cancelled;
	OnEventUpdated.Broadcast(*Event);

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::RSVPEvent(const FString& EventID, bool bGoing)
{
	FUWEventInfo* Event = EventCache.Find(EventID);
	if (!Event)
	{
		return false;
	}

	if (bGoing)
	{
		if (Event->MaxAttendees > 0 && Event->AttendeeCount >= Event->MaxAttendees)
		{
			return false;
		}

		MyEventRSVPs.AddUnique(EventID);
		Event->AttendeeCount++;
	}
	else
	{
		MyEventRSVPs.Remove(EventID);
		Event->AttendeeCount = FMath::Max(0, Event->AttendeeCount - 1);
	}

	OnEventRSVP.Broadcast(*Event);
	SaveData();

	// TODO: Send to server
	return true;
}

bool UUWGroupSubsystem::IsGoingToEvent(const FString& EventID) const
{
	return MyEventRSVPs.Contains(EventID);
}

TArray<FUWEventRSVP> UUWGroupSubsystem::GetEventAttendees(const FString& EventID) const
{
	if (const FUWEventRSVPArray* RSVPArray = EventAttendeesCache.Find(EventID))
	{
		return RSVPArray->RSVPs;
	}
	return TArray<FUWEventRSVP>();
}

bool UUWGroupSubsystem::JoinEventInstance(const FString& EventID)
{
	FUWEventInfo Event;
	if (!GetEvent(EventID, Event))
	{
		return false;
	}

	if (Event.InstanceID.IsEmpty())
	{
		return false;
	}

	if (UUWInstanceSubsystem* InstanceSubsystem = GetGameInstance()->GetSubsystem<UUWInstanceSubsystem>())
	{
		return InstanceSubsystem->JoinInstance(Event.InstanceID);
	}

	return false;
}

void UUWGroupSubsystem::CheckEventStartTimes()
{
	FDateTime Now = FDateTime::Now();

	for (const FString& EventID : MyEventRSVPs)
	{
		FUWEventInfo* Event = EventCache.Find(EventID);
		if (!Event)
		{
			continue;
		}

		// Notify 15 minutes before
		FTimespan TimeTillStart = Event->StartTime - Now;
		if (TimeTillStart.GetTotalMinutes() <= 15 && TimeTillStart.GetTotalMinutes() > 14)
		{
			OnEventStarting.Broadcast(*Event);
		}

		// Update status if started
		if (Event->StartTime <= Now && Event->Status == EUWEventStatus::Scheduled)
		{
			Event->Status = EUWEventStatus::Live;
			OnEventUpdated.Broadcast(*Event);
		}

		// Update status if ended
		if (Event->EndTime <= Now && Event->Status == EUWEventStatus::Live)
		{
			Event->Status = EUWEventStatus::Ended;
			OnEventUpdated.Broadcast(*Event);
		}
	}
}

void UUWGroupSubsystem::LoadData()
{
	// TODO: Load from save game
}

void UUWGroupSubsystem::SaveData()
{
	// TODO: Save to save game
}
