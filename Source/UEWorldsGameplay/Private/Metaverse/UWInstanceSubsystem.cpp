// Copyright NALWorlds Team. All Rights Reserved.

#include "Metaverse/UWInstanceSubsystem.h"
#include "Social/UWSocialSubsystem.h"
#include "Moderation/UWModerationSubsystem.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UUWInstanceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Set up periodic cleanup
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			UpdateTimerHandle,
			this,
			&UUWInstanceSubsystem::CleanupExpiredInvites,
			60.0f,
			true
		);
	}
}

void UUWInstanceSubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}

	Super::Deinitialize();
}

bool UUWInstanceSubsystem::IsInstanceOwner() const
{
	return CurrentInstance.Owner.PlayerID == GetLocalPlayerID();
}

bool UUWInstanceSubsystem::CreateInstance(const FUWInstanceCreateParams& Params)
{
	if (!CanCreateInstance(Params.WorldID))
	{
		return false;
	}

	// Leave current instance if any
	if (IsInInstance())
	{
		LeaveInstance();
	}

	// Create new instance
	FUWInstanceInfo NewInstance;
	NewInstance.InstanceID = FGuid::NewGuid().ToString();
	NewInstance.WorldID = Params.WorldID;
	NewInstance.Privacy = Params.Privacy;
	NewInstance.Region = Params.Region;
	NewInstance.MaxPlayers = FMath::Clamp(Params.MaxPlayers, 1, 100);
	NewInstance.GroupID = Params.GroupID;
	NewInstance.bAgeRestricted = Params.bAgeRestricted;
	NewInstance.CustomName = Params.CustomName;
	NewInstance.Status = EUWInstanceStatus::Creating;
	NewInstance.CreatedAt = FDateTime::Now();

	// Set owner
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		NewInstance.Owner = SocialSubsystem->GetLocalProfile();
	}

	// TODO: Send create request to server
	// For now, simulate success
	NewInstance.Status = EUWInstanceStatus::Active;
	NewInstance.PlayerCount = 1;
	NewInstance.Players.Add(NewInstance.Owner);

	CurrentInstance = NewInstance;
	InvitedPlayers.Empty();
	BannedFromInstance.Empty();

	OnInstanceCreated.Broadcast(NewInstance);
	OnInstanceJoinResult.Broadcast(EUWInstanceJoinResult::Success, NewInstance);

	return true;
}

bool UUWInstanceSubsystem::CanCreateInstance(const FString& WorldID) const
{
	// TODO: Check world requirements, permissions, trust level, etc.
	return true;
}

bool UUWInstanceSubsystem::JoinInstance(const FString& InstanceID)
{
	// Find instance in cache
	FUWInstanceInfo* Instance = CachedInstances.FindByPredicate([&InstanceID](const FUWInstanceInfo& I) {
		return I.InstanceID == InstanceID;
	});

	if (!Instance)
	{
		// TODO: Fetch instance from server
		OnInstanceJoinResult.Broadcast(EUWInstanceJoinResult::NotFound, FUWInstanceInfo());
		return false;
	}

	// Check if can join
	EUWInstanceJoinResult JoinResult = CanJoinInstance(*Instance);
	if (JoinResult != EUWInstanceJoinResult::Success)
	{
		OnInstanceJoinResult.Broadcast(JoinResult, *Instance);
		return false;
	}

	// Leave current instance
	if (IsInInstance())
	{
		LeaveInstance();
	}

	// TODO: Send join request to server
	CurrentInstance = *Instance;
	CurrentInstance.PlayerCount++;

	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		CurrentInstance.Players.Add(SocialSubsystem->GetLocalProfile());
	}

	OnInstanceJoinResult.Broadcast(EUWInstanceJoinResult::Success, CurrentInstance);

	return true;
}

bool UUWInstanceSubsystem::JoinOrCreateInstance(const FString& WorldID, EUWInstancePrivacy PreferredPrivacy)
{
	// Search for existing public instances
	TArray<FUWInstanceInfo> PublicInstances = GetPublicInstances(WorldID);

	// Filter for joinable instances
	for (const FUWInstanceInfo& Instance : PublicInstances)
	{
		if (CanJoinInstance(Instance) == EUWInstanceJoinResult::Success)
		{
			return JoinInstance(Instance.InstanceID);
		}
	}

	// No joinable instance found, create new one
	FUWInstanceCreateParams Params;
	Params.WorldID = WorldID;
	Params.Privacy = PreferredPrivacy;
	return CreateInstance(Params);
}

bool UUWInstanceSubsystem::JoinFriend(const FString& FriendID)
{
	// Get friend locations
	TArray<FUWInstanceInfo> FriendInstances = GetFriendLocations();

	for (const FUWInstanceInfo& Instance : FriendInstances)
	{
		for (const FUWPlayerProfile& Player : Instance.Players)
		{
			if (Player.PlayerID == FriendID)
			{
				return JoinInstance(Instance.InstanceID);
			}
		}
	}

	return false;
}

EUWInstanceJoinResult UUWInstanceSubsystem::CanJoinInstance(const FUWInstanceInfo& Instance) const
{
	FString LocalID = GetLocalPlayerID();

	// Check if banned
	if (BannedFromInstance.Contains(LocalID))
	{
		return EUWInstanceJoinResult::Banned;
	}

	// Check if full
	if (Instance.PlayerCount >= Instance.MaxPlayers)
	{
		return EUWInstanceJoinResult::InstanceFull;
	}

	// Check trust level
	if (UUWModerationSubsystem* ModerationSubsystem = GetGameInstance()->GetSubsystem<UUWModerationSubsystem>())
	{
		// TODO: Check instance trust requirements
	}

	// Check privacy
	switch (Instance.Privacy)
	{
	case EUWInstancePrivacy::Public:
		return EUWInstanceJoinResult::Success;

	case EUWInstancePrivacy::FriendsPlus:
	case EUWInstancePrivacy::FriendsOnly:
		if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
		{
			// Check if owner is friend
			if (SocialSubsystem->IsFriend(Instance.Owner.PlayerID))
			{
				return EUWInstanceJoinResult::Success;
			}

			// For friends+, check if any player is friend
			if (Instance.Privacy == EUWInstancePrivacy::FriendsPlus)
			{
				for (const FUWPlayerProfile& Player : Instance.Players)
				{
					if (SocialSubsystem->IsFriend(Player.PlayerID))
					{
						return EUWInstanceJoinResult::Success;
					}
				}
			}
		}
		return EUWInstanceJoinResult::PrivacyDenied;

	case EUWInstancePrivacy::InvitePlus:
	case EUWInstancePrivacy::InviteOnly:
		if (InvitedPlayers.Contains(LocalID))
		{
			return EUWInstanceJoinResult::Success;
		}
		return EUWInstanceJoinResult::NotInvited;

	case EUWInstancePrivacy::Group:
		// TODO: Check group membership
		return EUWInstanceJoinResult::PrivacyDenied;

	case EUWInstancePrivacy::Private:
		if (Instance.Owner.PlayerID == LocalID)
		{
			return EUWInstanceJoinResult::Success;
		}
		return EUWInstanceJoinResult::PrivacyDenied;

	default:
		return EUWInstanceJoinResult::ServerError;
	}
}

void UUWInstanceSubsystem::LeaveInstance()
{
	if (!IsInInstance())
	{
		return;
	}

	// TODO: Send leave request to server
	CurrentInstance = FUWInstanceInfo();
	InvitedPlayers.Empty();

	OnInstanceLeft.Broadcast();
}

void UUWInstanceSubsystem::SearchInstances(const FUWInstanceSearchFilter& Filter)
{
	TArray<FUWInstanceInfo> Results;

	for (const FUWInstanceInfo& Instance : CachedInstances)
	{
		// Apply filters
		if (!Filter.WorldID.IsEmpty() && Instance.WorldID != Filter.WorldID)
		{
			continue;
		}

		if (Filter.bExcludeFull && Instance.PlayerCount >= Instance.MaxPlayers)
		{
			continue;
		}

		if (Filter.bExcludeAgeRestricted && Instance.bAgeRestricted)
		{
			continue;
		}

		if (Filter.PrivacyFilter.Num() > 0 && !Filter.PrivacyFilter.Contains(Instance.Privacy))
		{
			continue;
		}

		if (Instance.PlayerCount < Filter.MinPlayers || Instance.PlayerCount > Filter.MaxPlayers)
		{
			continue;
		}

		if (Filter.bFriendsOnly)
		{
			bool bHasFriend = false;
			if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
			{
				for (const FUWPlayerProfile& Player : Instance.Players)
				{
					if (SocialSubsystem->IsFriend(Player.PlayerID))
					{
						bHasFriend = true;
						break;
					}
				}
			}

			if (!bHasFriend)
			{
				continue;
			}
		}

		Results.Add(Instance);
	}

	OnInstancesFound.Broadcast(Results);
}

TArray<FUWInstanceInfo> UUWInstanceSubsystem::GetPublicInstances(const FString& WorldID) const
{
	TArray<FUWInstanceInfo> PublicInstances;

	for (const FUWInstanceInfo& Instance : CachedInstances)
	{
		if (Instance.WorldID == WorldID && Instance.Privacy == EUWInstancePrivacy::Public && Instance.Status == EUWInstanceStatus::Active)
		{
			PublicInstances.Add(Instance);
		}
	}

	return PublicInstances;
}

TArray<FUWInstanceInfo> UUWInstanceSubsystem::GetInstancesWithFriends() const
{
	TArray<FUWInstanceInfo> FriendInstances;

	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		for (const FUWInstanceInfo& Instance : CachedInstances)
		{
			for (const FUWPlayerProfile& Player : Instance.Players)
			{
				if (SocialSubsystem->IsFriend(Player.PlayerID))
				{
					FriendInstances.Add(Instance);
					break;
				}
			}
		}
	}

	return FriendInstances;
}

TArray<FUWInstanceInfo> UUWInstanceSubsystem::GetFriendLocations() const
{
	return GetInstancesWithFriends();
}

bool UUWInstanceSubsystem::SetInstancePrivacy(EUWInstancePrivacy Privacy)
{
	if (!IsInstanceOwner())
	{
		return false;
	}

	CurrentInstance.Privacy = Privacy;
	OnInstanceUpdated.Broadcast(CurrentInstance);

	// TODO: Send to server
	return true;
}

bool UUWInstanceSubsystem::SetInstanceMaxPlayers(int32 MaxPlayers)
{
	if (!IsInstanceOwner())
	{
		return false;
	}

	CurrentInstance.MaxPlayers = FMath::Clamp(MaxPlayers, CurrentInstance.PlayerCount, 100);
	OnInstanceUpdated.Broadcast(CurrentInstance);

	// TODO: Send to server
	return true;
}

bool UUWInstanceSubsystem::TransferInstanceOwnership(const FString& NewOwnerID)
{
	if (!IsInstanceOwner())
	{
		return false;
	}

	for (const FUWPlayerProfile& Player : CurrentInstance.Players)
	{
		if (Player.PlayerID == NewOwnerID)
		{
			CurrentInstance.Owner = Player;
			OnInstanceUpdated.Broadcast(CurrentInstance);

			// TODO: Send to server
			return true;
		}
	}

	return false;
}

bool UUWInstanceSubsystem::CloseInstance()
{
	if (!IsInstanceOwner())
	{
		return false;
	}

	CurrentInstance.Status = EUWInstanceStatus::Closing;

	// TODO: Send to server, kick all players

	LeaveInstance();
	return true;
}

bool UUWInstanceSubsystem::InviteToInstance(const FString& PlayerID, const FString& Message)
{
	if (!CanInviteToInstance())
	{
		return false;
	}

	// Check if already in instance
	for (const FUWPlayerProfile& Player : CurrentInstance.Players)
	{
		if (Player.PlayerID == PlayerID)
		{
			return false;
		}
	}

	// Check if blocked
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (SocialSubsystem->IsPlayerBlocked(PlayerID))
		{
			return false;
		}
	}

	InvitedPlayers.AddUnique(PlayerID);

	FUWInstanceInvite Invite;
	Invite.InviteID = FGuid::NewGuid().ToString();
	Invite.Instance = CurrentInstance;
	Invite.Message = Message;
	Invite.SentAt = FDateTime::Now();
	Invite.ExpiresAt = FDateTime::Now() + FTimespan::FromHours(1);

	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		Invite.Inviter = SocialSubsystem->GetLocalProfile();
	}

	// TODO: Send to server
	return true;
}

bool UUWInstanceSubsystem::CanInviteToInstance() const
{
	if (!IsInInstance())
	{
		return false;
	}

	// Check privacy settings
	switch (CurrentInstance.Privacy)
	{
	case EUWInstancePrivacy::Public:
	case EUWInstancePrivacy::FriendsPlus:
	case EUWInstancePrivacy::FriendsOnly:
		return true; // Anyone can invite

	case EUWInstancePrivacy::InvitePlus:
		return true; // Anyone in instance can invite

	case EUWInstancePrivacy::InviteOnly:
	case EUWInstancePrivacy::Private:
		return IsInstanceOwner(); // Only owner can invite

	case EUWInstancePrivacy::Group:
		return true; // Group members can invite other members

	default:
		return false;
	}
}

bool UUWInstanceSubsystem::AcceptInvite(const FString& InviteID)
{
	int32 Index = PendingInvites.IndexOfByPredicate([&InviteID](const FUWInstanceInvite& I) {
		return I.InviteID == InviteID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	FUWInstanceInvite Invite = PendingInvites[Index];
	PendingInvites.RemoveAt(Index);

	return JoinInstance(Invite.Instance.InstanceID);
}

bool UUWInstanceSubsystem::DeclineInvite(const FString& InviteID)
{
	int32 Index = PendingInvites.IndexOfByPredicate([&InviteID](const FUWInstanceInvite& I) {
		return I.InviteID == InviteID;
	});

	if (Index == INDEX_NONE)
	{
		return false;
	}

	PendingInvites.RemoveAt(Index);
	return true;
}

bool UUWInstanceSubsystem::KickPlayer(const FString& PlayerID)
{
	if (!IsInstanceOwner())
	{
		return false;
	}

	// Can't kick yourself
	if (PlayerID == GetLocalPlayerID())
	{
		return false;
	}

	// TODO: Send kick to server
	CurrentInstance.Players.RemoveAll([&PlayerID](const FUWPlayerProfile& P) {
		return P.PlayerID == PlayerID;
	});
	CurrentInstance.PlayerCount = CurrentInstance.Players.Num();

	OnPlayerLeftInstance.Broadcast(PlayerID);
	OnInstanceUpdated.Broadcast(CurrentInstance);

	return true;
}

bool UUWInstanceSubsystem::BanPlayerFromInstance(const FString& PlayerID)
{
	if (!KickPlayer(PlayerID))
	{
		return false;
	}

	BannedFromInstance.AddUnique(PlayerID);
	InvitedPlayers.Remove(PlayerID);

	return true;
}

FString UUWInstanceSubsystem::GetLocalPlayerID() const
{
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		return SocialSubsystem->GetLocalProfile().PlayerID;
	}
	return FString();
}

void UUWInstanceSubsystem::HandleInstanceUpdate(const FUWInstanceInfo& Instance)
{
	if (Instance.InstanceID == CurrentInstance.InstanceID)
	{
		CurrentInstance = Instance;
		OnInstanceUpdated.Broadcast(CurrentInstance);
	}

	// Update cache
	int32 Index = CachedInstances.IndexOfByPredicate([&Instance](const FUWInstanceInfo& I) {
		return I.InstanceID == Instance.InstanceID;
	});

	if (Index != INDEX_NONE)
	{
		CachedInstances[Index] = Instance;
	}
	else
	{
		CachedInstances.Add(Instance);
	}
}

void UUWInstanceSubsystem::HandlePlayerJoined(const FUWPlayerProfile& Player)
{
	CurrentInstance.Players.Add(Player);
	CurrentInstance.PlayerCount = CurrentInstance.Players.Num();

	OnPlayerJoinedInstance.Broadcast(Player);
	OnInstanceUpdated.Broadcast(CurrentInstance);
}

void UUWInstanceSubsystem::HandlePlayerLeft(const FString& PlayerID)
{
	CurrentInstance.Players.RemoveAll([&PlayerID](const FUWPlayerProfile& P) {
		return P.PlayerID == PlayerID;
	});
	CurrentInstance.PlayerCount = CurrentInstance.Players.Num();

	OnPlayerLeftInstance.Broadcast(PlayerID);
	OnInstanceUpdated.Broadcast(CurrentInstance);
}

void UUWInstanceSubsystem::HandleIncomingInvite(const FUWInstanceInvite& Invite)
{
	// Check if blocked
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (SocialSubsystem->IsPlayerBlocked(Invite.Inviter.PlayerID))
		{
			return;
		}
	}

	PendingInvites.Add(Invite);
	OnInstanceInviteReceived.Broadcast(Invite);
}

void UUWInstanceSubsystem::CleanupExpiredInvites()
{
	FDateTime Now = FDateTime::Now();

	PendingInvites.RemoveAll([&Now](const FUWInstanceInvite& I) {
		return I.ExpiresAt < Now;
	});
}
