// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWSocialSubsystem.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UUWSocialSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Set up periodic cleanup timer
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			CleanupTimerHandle,
			this,
			&UUWSocialSubsystem::CleanupExpiredInvites,
			60.0f, // Every minute
			true
		);
	}
}

void UUWSocialSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CleanupTimerHandle);
	}

	Super::Deinitialize();
}

void UUWSocialSubsystem::SetLocalProfile(const FUWPlayerProfile& Profile)
{
	LocalProfile = Profile;
	ProfileCache.Add(Profile.PlayerID, Profile);
}

void UUWSocialSubsystem::SetOnlineStatus(EUWOnlineStatus Status)
{
	LocalProfile.OnlineStatus = Status;
	// TODO: Send to server
}

void UUWSocialSubsystem::SetCurrentWorld(const FString& WorldID, const FString& WorldName)
{
	LocalProfile.CurrentWorldID = WorldID;
	LocalProfile.CurrentWorldName = WorldName;
	// TODO: Send to server
}

bool UUWSocialSubsystem::GetPlayerProfile(const FString& PlayerID, FUWPlayerProfile& OutProfile) const
{
	if (const FUWPlayerProfile* Cached = ProfileCache.Find(PlayerID))
	{
		OutProfile = *Cached;
		return true;
	}

	// Check friends
	if (const FUWFriendData* Friend = FindFriend(PlayerID))
	{
		OutProfile = Friend->Profile;
		return true;
	}

	return false;
}

TArray<FUWFriendData> UUWSocialSubsystem::GetOnlineFriends() const
{
	TArray<FUWFriendData> OnlineFriends;
	for (const FUWFriendData& Friend : Friends)
	{
		if (Friend.Profile.OnlineStatus != EUWOnlineStatus::Offline &&
			Friend.Profile.OnlineStatus != EUWOnlineStatus::Invisible)
		{
			OnlineFriends.Add(Friend);
		}
	}
	return OnlineFriends;
}

TArray<FUWFriendData> UUWSocialSubsystem::GetFriendsInWorld(const FString& WorldID) const
{
	TArray<FUWFriendData> WorldFriends;
	for (const FUWFriendData& Friend : Friends)
	{
		if (Friend.Profile.CurrentWorldID == WorldID &&
			Friend.Profile.OnlineStatus != EUWOnlineStatus::Offline)
		{
			WorldFriends.Add(Friend);
		}
	}
	return WorldFriends;
}

TArray<FUWFriendData> UUWSocialSubsystem::GetBestFriends() const
{
	TArray<FUWFriendData> BestFriends;
	for (const FUWFriendData& Friend : Friends)
	{
		if (Friend.Relationship == EUWRelationshipType::BestFriend)
		{
			BestFriends.Add(Friend);
		}
	}
	return BestFriends;
}

TArray<FUWFriendData> UUWSocialSubsystem::GetFavoriteFriends() const
{
	TArray<FUWFriendData> Favorites;
	for (const FUWFriendData& Friend : Friends)
	{
		if (Friend.bIsFavorite)
		{
			Favorites.Add(Friend);
		}
	}
	return Favorites;
}

bool UUWSocialSubsystem::IsFriend(const FString& PlayerID) const
{
	return FindFriend(PlayerID) != nullptr;
}

bool UUWSocialSubsystem::IsBestFriend(const FString& PlayerID) const
{
	if (const FUWFriendData* Friend = FindFriend(PlayerID))
	{
		return Friend->Relationship == EUWRelationshipType::BestFriend;
	}
	return false;
}

EUWRelationshipType UUWSocialSubsystem::GetRelationship(const FString& PlayerID) const
{
	// Check if blocked
	if (IsPlayerBlocked(PlayerID))
	{
		return EUWRelationshipType::Blocked;
	}

	// Check if friend
	if (const FUWFriendData* Friend = FindFriend(PlayerID))
	{
		return Friend->Relationship;
	}

	// Check outgoing requests
	for (const FUWFriendRequest& Request : OutgoingRequests)
	{
		if (Request.Sender.PlayerID == PlayerID)
		{
			return EUWRelationshipType::FriendRequestSent;
		}
	}

	// Check incoming requests
	for (const FUWFriendRequest& Request : IncomingRequests)
	{
		if (Request.Sender.PlayerID == PlayerID)
		{
			return EUWRelationshipType::FriendRequestReceived;
		}
	}

	return EUWRelationshipType::None;
}

bool UUWSocialSubsystem::SendFriendRequest(const FString& PlayerID, const FString& Message)
{
	// Can't send to self
	if (PlayerID == LocalProfile.PlayerID)
	{
		return false;
	}

	// Can't send if blocked
	if (IsPlayerBlocked(PlayerID))
	{
		return false;
	}

	// Can't send if already friends
	if (IsFriend(PlayerID))
	{
		return false;
	}

	// Check if already sent
	for (const FUWFriendRequest& Request : OutgoingRequests)
	{
		if (Request.Sender.PlayerID == PlayerID)
		{
			return false;
		}
	}

	// Create request
	FUWFriendRequest Request;
	Request.RequestID = FGuid::NewGuid().ToString();
	Request.Sender = LocalProfile;
	Request.Message = Message;
	Request.Status = EUWFriendRequestStatus::Pending;
	Request.RequestedAt = FDateTime::Now();

	OutgoingRequests.Add(Request);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::AcceptFriendRequest(const FString& RequestID)
{
	int32 Index = IncomingRequests.IndexOfByPredicate([&RequestID](const FUWFriendRequest& R) {
		return R.RequestID == RequestID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	FUWFriendRequest Request = IncomingRequests[Index];
	IncomingRequests.RemoveAt(Index);

	// Create friend entry
	FUWFriendData NewFriend;
	NewFriend.Profile = Request.Sender;
	NewFriend.Relationship = EUWRelationshipType::Friend;
	NewFriend.FriendsSince = FDateTime::Now();

	AddFriend(NewFriend);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::DeclineFriendRequest(const FString& RequestID)
{
	int32 Index = IncomingRequests.IndexOfByPredicate([&RequestID](const FUWFriendRequest& R) {
		return R.RequestID == RequestID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	IncomingRequests.RemoveAt(Index);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::CancelFriendRequest(const FString& RequestID)
{
	int32 Index = OutgoingRequests.IndexOfByPredicate([&RequestID](const FUWFriendRequest& R) {
		return R.RequestID == RequestID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	OutgoingRequests.RemoveAt(Index);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::RemoveFriend(const FString& PlayerID)
{
	int32 Index = Friends.IndexOfByPredicate([&PlayerID](const FUWFriendData& F) {
		return F.Profile.PlayerID == PlayerID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	Friends.RemoveAt(Index);
	OnFriendRemoved.Broadcast(PlayerID);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::SetBestFriend(const FString& PlayerID, bool bBestFriend)
{
	if (FUWFriendData* Friend = FindFriend(PlayerID))
	{
		Friend->Relationship = bBestFriend ? EUWRelationshipType::BestFriend : EUWRelationshipType::Friend;
		// TODO: Send to server
		return true;
	}
	return false;
}

bool UUWSocialSubsystem::SetFriendFavorite(const FString& PlayerID, bool bFavorite)
{
	if (FUWFriendData* Friend = FindFriend(PlayerID))
	{
		Friend->bIsFavorite = bFavorite;
		// TODO: Send to server
		return true;
	}
	return false;
}

bool UUWSocialSubsystem::SetFriendNickname(const FString& PlayerID, const FString& Nickname)
{
	if (FUWFriendData* Friend = FindFriend(PlayerID))
	{
		Friend->Nickname = Nickname;
		// TODO: Send to server
		return true;
	}
	return false;
}

bool UUWSocialSubsystem::IsPlayerBlocked(const FString& PlayerID) const
{
	return BlockedPlayers.ContainsByPredicate([&PlayerID](const FUWBlockedPlayer& B) {
		return B.PlayerID == PlayerID;
	});
}

bool UUWSocialSubsystem::BlockPlayer(const FString& PlayerID, const FString& Reason)
{
	// Can't block self
	if (PlayerID == LocalProfile.PlayerID)
	{
		return false;
	}

	// Already blocked
	if (IsPlayerBlocked(PlayerID))
	{
		return false;
	}

	// Get display name
	FString DisplayName;
	if (const FUWFriendData* Friend = FindFriend(PlayerID))
	{
		DisplayName = Friend->Profile.DisplayName;
	}

	// Remove from friends if applicable
	RemoveFriend(PlayerID);

	// Remove any pending requests
	IncomingRequests.RemoveAll([&PlayerID](const FUWFriendRequest& R) {
		return R.Sender.PlayerID == PlayerID;
	});
	OutgoingRequests.RemoveAll([&PlayerID](const FUWFriendRequest& R) {
		return R.Sender.PlayerID == PlayerID;
	});

	// Add to blocked list
	FUWBlockedPlayer Blocked;
	Blocked.PlayerID = PlayerID;
	Blocked.DisplayName = DisplayName;
	Blocked.Reason = Reason;
	Blocked.BlockedAt = FDateTime::Now();

	BlockedPlayers.Add(Blocked);
	OnPlayerBlocked.Broadcast(Blocked);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::UnblockPlayer(const FString& PlayerID)
{
	int32 Index = BlockedPlayers.IndexOfByPredicate([&PlayerID](const FUWBlockedPlayer& B) {
		return B.PlayerID == PlayerID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	BlockedPlayers.RemoveAt(Index);
	OnPlayerUnblocked.Broadcast(PlayerID);

	// TODO: Send to server
	return true;
}

void UUWSocialSubsystem::SetPrivacySettings(const FUWPrivacySettings& Settings)
{
	PrivacySettings = Settings;
	// TODO: Send to server
}

bool UUWSocialSubsystem::IsActionAllowed(const FString& PlayerID, EUWPrivacySetting Setting) const
{
	switch (Setting)
	{
	case EUWPrivacySetting::Everyone:
		return !IsPlayerBlocked(PlayerID);

	case EUWPrivacySetting::FriendsOnly:
		return IsFriend(PlayerID) && !IsPlayerBlocked(PlayerID);

	case EUWPrivacySetting::BestFriendsOnly:
		return IsBestFriend(PlayerID) && !IsPlayerBlocked(PlayerID);

	case EUWPrivacySetting::Nobody:
		return false;
	}

	return false;
}

bool UUWSocialSubsystem::IsPartyLeader() const
{
	for (const FUWPartyMember& Member : CurrentParty.Members)
	{
		if (Member.Profile.PlayerID == LocalProfile.PlayerID)
		{
			return Member.bIsLeader;
		}
	}
	return false;
}

bool UUWSocialSubsystem::CreateParty(int32 MaxSize, bool bPublic)
{
	if (IsInParty())
	{
		return false;
	}

	CurrentParty.PartyID = FGuid::NewGuid().ToString();
	CurrentParty.MaxSize = FMath::Clamp(MaxSize, 2, 16);
	CurrentParty.bIsPublic = bPublic;

	FUWPartyMember Self;
	Self.Profile = LocalProfile;
	Self.bIsLeader = true;
	Self.JoinedAt = FDateTime::Now();

	CurrentParty.Members.Add(Self);
	OnPartyUpdated.Broadcast(CurrentParty);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::LeaveParty()
{
	if (!IsInParty())
	{
		return false;
	}

	CurrentParty = FUWPartyData();
	OnPartyLeft.Broadcast();

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::InviteToParty(const FString& PlayerID)
{
	if (!IsInParty())
	{
		return false;
	}

	if (CurrentParty.Members.Num() >= CurrentParty.MaxSize)
	{
		return false;
	}

	if (IsPlayerBlocked(PlayerID))
	{
		return false;
	}

	return SendInvite(PlayerID, EUWInviteType::Party, CurrentParty.PartyID);
}

bool UUWSocialSubsystem::KickFromParty(const FString& PlayerID)
{
	if (!IsPartyLeader())
	{
		return false;
	}

	int32 Index = CurrentParty.Members.IndexOfByPredicate([&PlayerID](const FUWPartyMember& M) {
		return M.Profile.PlayerID == PlayerID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	// Can't kick self
	if (PlayerID == LocalProfile.PlayerID)
	{
		return false;
	}

	CurrentParty.Members.RemoveAt(Index);
	OnPartyUpdated.Broadcast(CurrentParty);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::TransferPartyLeadership(const FString& PlayerID)
{
	if (!IsPartyLeader())
	{
		return false;
	}

	FUWPartyMember* NewLeader = CurrentParty.Members.FindByPredicate([&PlayerID](const FUWPartyMember& M) {
		return M.Profile.PlayerID == PlayerID;
	});

	if (!NewLeader)
	{
		return false;
	}

	// Remove leadership from current leader
	for (FUWPartyMember& Member : CurrentParty.Members)
	{
		Member.bIsLeader = (Member.Profile.PlayerID == PlayerID);
	}

	OnPartyUpdated.Broadcast(CurrentParty);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::SetPartyPublic(bool bPublic)
{
	if (!IsPartyLeader())
	{
		return false;
	}

	CurrentParty.bIsPublic = bPublic;
	OnPartyUpdated.Broadcast(CurrentParty);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::SendInvite(const FString& PlayerID, EUWInviteType Type, const FString& TargetID, const FString& Message)
{
	if (IsPlayerBlocked(PlayerID))
	{
		return false;
	}

	FUWInvite Invite;
	Invite.InviteID = FGuid::NewGuid().ToString();
	Invite.InviteType = Type;
	Invite.Sender = LocalProfile;
	Invite.TargetID = TargetID;
	Invite.Message = Message;
	Invite.SentAt = FDateTime::Now();
	Invite.ExpiresAt = FDateTime::Now() + FTimespan::FromMinutes(30);

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::AcceptInvite(const FString& InviteID)
{
	int32 Index = PendingInvites.IndexOfByPredicate([&InviteID](const FUWInvite& I) {
		return I.InviteID == InviteID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	FUWInvite Invite = PendingInvites[Index];
	PendingInvites.RemoveAt(Index);

	// Handle based on type
	switch (Invite.InviteType)
	{
	case EUWInviteType::Party:
		// Join party - handled by server
		break;

	case EUWInviteType::World:
	case EUWInviteType::Instance:
		// Travel to world - handled by caller
		break;

	default:
		break;
	}

	// TODO: Send to server
	return true;
}

bool UUWSocialSubsystem::DeclineInvite(const FString& InviteID)
{
	int32 Index = PendingInvites.IndexOfByPredicate([&InviteID](const FUWInvite& I) {
		return I.InviteID == InviteID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	PendingInvites.RemoveAt(Index);

	// TODO: Send to server
	return true;
}

FUWFriendData* UUWSocialSubsystem::FindFriend(const FString& PlayerID)
{
	return Friends.FindByPredicate([&PlayerID](const FUWFriendData& F) {
		return F.Profile.PlayerID == PlayerID;
	});
}

const FUWFriendData* UUWSocialSubsystem::FindFriend(const FString& PlayerID) const
{
	return Friends.FindByPredicate([&PlayerID](const FUWFriendData& F) {
		return F.Profile.PlayerID == PlayerID;
	});
}

void UUWSocialSubsystem::AddFriend(const FUWFriendData& FriendData)
{
	Friends.Add(FriendData);
	ProfileCache.Add(FriendData.Profile.PlayerID, FriendData.Profile);
	OnFriendAdded.Broadcast(FriendData);
}

void UUWSocialSubsystem::HandleIncomingFriendRequest(const FUWFriendRequest& Request)
{
	// Ignore if blocked
	if (IsPlayerBlocked(Request.Sender.PlayerID))
	{
		return;
	}

	// Check privacy settings
	if (!IsActionAllowed(Request.Sender.PlayerID, PrivacySettings.FriendRequests))
	{
		return;
	}

	IncomingRequests.Add(Request);
	OnFriendRequestReceived.Broadcast(Request);
}

void UUWSocialSubsystem::HandleFriendStatusUpdate(const FString& PlayerID, EUWOnlineStatus Status, const FString& WorldID, const FString& WorldName)
{
	if (FUWFriendData* Friend = FindFriend(PlayerID))
	{
		Friend->Profile.OnlineStatus = Status;
		Friend->Profile.CurrentWorldID = WorldID;
		Friend->Profile.CurrentWorldName = WorldName;
		Friend->Profile.LastOnline = FDateTime::Now();

		OnFriendStatusChanged.Broadcast(*Friend);
	}
}

void UUWSocialSubsystem::HandleIncomingInvite(const FUWInvite& Invite)
{
	// Ignore if blocked
	if (IsPlayerBlocked(Invite.Sender.PlayerID))
	{
		return;
	}

	// Check privacy settings
	if (!IsActionAllowed(Invite.Sender.PlayerID, PrivacySettings.InstanceInvites))
	{
		return;
	}

	PendingInvites.Add(Invite);
	OnInviteReceived.Broadcast(Invite);
}

void UUWSocialSubsystem::HandlePartyUpdate(const FUWPartyData& Party)
{
	CurrentParty = Party;
	OnPartyUpdated.Broadcast(CurrentParty);
}

void UUWSocialSubsystem::CleanupExpiredInvites()
{
	FDateTime Now = FDateTime::Now();

	PendingInvites.RemoveAll([&Now](const FUWInvite& I) {
		return I.ExpiresAt < Now;
	});
}
