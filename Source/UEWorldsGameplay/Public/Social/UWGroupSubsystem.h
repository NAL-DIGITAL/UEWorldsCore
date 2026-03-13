// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWGroupTypes.h"
#include "UWGroupSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGroupJoined, const FUWGroupInfo&, Group);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGroupLeft, const FString&, GroupID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGroupUpdated, const FUWGroupInfo&, Group);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGroupInviteReceived, const FUWGroupInfo&, Group);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEventCreated, const FUWEventInfo&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEventUpdated, const FUWEventInfo&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEventRSVP, const FUWEventInfo&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEventStarting, const FUWEventInfo&, Event);

/**
 * Group subsystem - manages groups/clubs and events
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWGroupSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Groups ---

	// Get my groups
	UFUNCTION(BlueprintCallable, Category = "Group")
	TArray<FUWGroupInfo> GetMyGroups() const { return MyGroups; }

	// Get group by ID
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool GetGroup(const FString& GroupID, FUWGroupInfo& OutGroup) const;

	// Search groups
	UFUNCTION(BlueprintCallable, Category = "Group")
	TArray<FUWGroupInfo> SearchGroups(const FString& Query, int32 MaxResults = 20) const;

	// Get featured groups
	UFUNCTION(BlueprintCallable, Category = "Group")
	TArray<FUWGroupInfo> GetFeaturedGroups() const;

	// Create group
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool CreateGroup(const FString& Name, const FString& Description, EUWGroupType Type);

	// Join group
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool JoinGroup(const FString& GroupID);

	// Request to join group
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool RequestJoinGroup(const FString& GroupID, const FString& Message = TEXT(""));

	// Leave group
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool LeaveGroup(const FString& GroupID);

	// Is member of group
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool IsMemberOfGroup(const FString& GroupID) const;

	// Get my role in group
	UFUNCTION(BlueprintCallable, Category = "Group")
	EUWGroupRole GetMyRoleInGroup(const FString& GroupID) const;

	// Get group members
	UFUNCTION(BlueprintCallable, Category = "Group")
	TArray<FUWGroupMember> GetGroupMembers(const FString& GroupID) const;

	// --- Group Admin ---

	// Invite to group (admin+)
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool InviteToGroup(const FString& GroupID, const FString& PlayerID);

	// Kick from group (mod+)
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool KickFromGroup(const FString& GroupID, const FString& PlayerID);

	// Ban from group (mod+)
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool BanFromGroup(const FString& GroupID, const FString& PlayerID);

	// Set member role (admin+)
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool SetMemberRole(const FString& GroupID, const FString& PlayerID, EUWGroupRole Role);

	// Accept join request (mod+)
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool AcceptJoinRequest(const FString& GroupID, const FString& RequestID);

	// Decline join request (mod+)
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool DeclineJoinRequest(const FString& GroupID, const FString& RequestID);

	// Get pending join requests
	UFUNCTION(BlueprintCallable, Category = "Group")
	TArray<FUWGroupJoinRequest> GetPendingJoinRequests(const FString& GroupID) const;

	// Update group info (admin+)
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool UpdateGroupInfo(const FUWGroupInfo& GroupInfo);

	// Delete group (owner only)
	UFUNCTION(BlueprintCallable, Category = "Group")
	bool DeleteGroup(const FString& GroupID);

	// --- Events ---

	// Get upcoming events
	UFUNCTION(BlueprintCallable, Category = "Event")
	TArray<FUWEventInfo> GetUpcomingEvents() const;

	// Get events for group
	UFUNCTION(BlueprintCallable, Category = "Event")
	TArray<FUWEventInfo> GetGroupEvents(const FString& GroupID) const;

	// Get my events (hosting or attending)
	UFUNCTION(BlueprintCallable, Category = "Event")
	TArray<FUWEventInfo> GetMyEvents() const;

	// Get event by ID
	UFUNCTION(BlueprintCallable, Category = "Event")
	bool GetEvent(const FString& EventID, FUWEventInfo& OutEvent) const;

	// Search events
	UFUNCTION(BlueprintCallable, Category = "Event")
	TArray<FUWEventInfo> SearchEvents(const FString& Query, int32 MaxResults = 20) const;

	// Create event
	UFUNCTION(BlueprintCallable, Category = "Event")
	bool CreateEvent(const FUWEventInfo& EventInfo);

	// Update event (host only)
	UFUNCTION(BlueprintCallable, Category = "Event")
	bool UpdateEvent(const FUWEventInfo& EventInfo);

	// Cancel event (host only)
	UFUNCTION(BlueprintCallable, Category = "Event")
	bool CancelEvent(const FString& EventID);

	// RSVP to event
	UFUNCTION(BlueprintCallable, Category = "Event")
	bool RSVPEvent(const FString& EventID, bool bGoing);

	// Am I going to event
	UFUNCTION(BlueprintCallable, Category = "Event")
	bool IsGoingToEvent(const FString& EventID) const;

	// Get event attendees
	UFUNCTION(BlueprintCallable, Category = "Event")
	TArray<FUWEventRSVP> GetEventAttendees(const FString& EventID) const;

	// Join event instance
	UFUNCTION(BlueprintCallable, Category = "Event")
	bool JoinEventInstance(const FString& EventID);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Group|Events")
	FOnGroupJoined OnGroupJoined;

	UPROPERTY(BlueprintAssignable, Category = "Group|Events")
	FOnGroupLeft OnGroupLeft;

	UPROPERTY(BlueprintAssignable, Category = "Group|Events")
	FOnGroupUpdated OnGroupUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Group|Events")
	FOnGroupInviteReceived OnGroupInviteReceived;

	UPROPERTY(BlueprintAssignable, Category = "Event|Events")
	FOnEventCreated OnEventCreated;

	UPROPERTY(BlueprintAssignable, Category = "Event|Events")
	FOnEventUpdated OnEventUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Event|Events")
	FOnEventRSVP OnEventRSVP;

	UPROPERTY(BlueprintAssignable, Category = "Event|Events")
	FOnEventStarting OnEventStarting;

protected:
	// My groups
	UPROPERTY()
	TArray<FUWGroupInfo> MyGroups;

	// My role in each group
	UPROPERTY()
	TMap<FString, EUWGroupRole> MyGroupRoles;

	// Cached groups
	UPROPERTY()
	TMap<FString, FUWGroupInfo> GroupCache;

	// Cached group members
	UPROPERTY()
	TMap<FString, FUWGroupMemberArray> GroupMembersCache;

	// My events (attending)
	UPROPERTY()
	TArray<FString> MyEventRSVPs;

	// Cached events
	UPROPERTY()
	TMap<FString, FUWEventInfo> EventCache;

	// Cached event attendees
	UPROPERTY()
	TMap<FString, FUWEventRSVPArray> EventAttendeesCache;

	// Pending group invites
	UPROPERTY()
	TArray<FUWGroupInfo> PendingGroupInvites;

	// Check event start times
	void CheckEventStartTimes();

	// Timer for event checks
	FTimerHandle EventCheckTimer;

	// Load/save
	void LoadData();
	void SaveData();
};
