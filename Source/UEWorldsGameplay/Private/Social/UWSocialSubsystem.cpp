// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWSocialSubsystem.h"
#include "UEWorldsGameplay.h"
#include "Engine/GameInstance.h"

UUWSocialSubsystem* UUWSocialSubsystem::Get(const UObject* WorldContextObject)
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

	return GI->GetSubsystem<UUWSocialSubsystem>();
}

void UUWSocialSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWSocial, Log, TEXT("UWSocialSubsystem initialized"));
}

void UUWSocialSubsystem::Deinitialize()
{
	KnownPlayers.Empty();
	Notifications.Empty();
	Super::Deinitialize();
}

// ========================================================================
// Friend Management
// ========================================================================

bool UUWSocialSubsystem::SendFriendRequest(const FString& PlayerID)
{
	if (PlayerID.IsEmpty())
	{
		return false;
	}

	if (IsBlocked(PlayerID))
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Cannot send friend request to blocked player %s"), *PlayerID);
		return false;
	}

	const EUWSocialRelationship Current = GetRelationship(PlayerID);
	if (Current == EUWSocialRelationship::Friend)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Player %s is already a friend"), *PlayerID);
		return false;
	}

	if (Current == EUWSocialRelationship::Pending)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Friend request already pending for player %s"), *PlayerID);
		return false;
	}

	SetRelationship(PlayerID, EUWSocialRelationship::Pending);
	UE_LOG(LogUWSocial, Log, TEXT("Sent friend request to %s"), *PlayerID);

	return true;
}

bool UUWSocialSubsystem::AcceptFriendRequest(const FString& PlayerID)
{
	const EUWSocialRelationship Current = GetRelationship(PlayerID);
	if (Current != EUWSocialRelationship::Pending)
	{
		return false;
	}

	SetRelationship(PlayerID, EUWSocialRelationship::Friend);

	FUWSocialPlayer* Player = KnownPlayers.Find(PlayerID);
	if (Player)
	{
		OnFriendAdded.Broadcast(*Player);
	}

	UE_LOG(LogUWSocial, Log, TEXT("Accepted friend request from %s"), *PlayerID);
	return true;
}

bool UUWSocialSubsystem::DeclineFriendRequest(const FString& PlayerID)
{
	const EUWSocialRelationship Current = GetRelationship(PlayerID);
	if (Current != EUWSocialRelationship::Pending)
	{
		return false;
	}

	SetRelationship(PlayerID, EUWSocialRelationship::None);
	UE_LOG(LogUWSocial, Log, TEXT("Declined friend request from %s"), *PlayerID);
	return true;
}

bool UUWSocialSubsystem::RemoveFriend(const FString& PlayerID)
{
	const EUWSocialRelationship Current = GetRelationship(PlayerID);
	if (Current != EUWSocialRelationship::Friend)
	{
		return false;
	}

	SetRelationship(PlayerID, EUWSocialRelationship::None);
	OnFriendRemoved.Broadcast(PlayerID);
	UE_LOG(LogUWSocial, Log, TEXT("Removed friend %s"), *PlayerID);
	return true;
}

TArray<FUWSocialPlayer> UUWSocialSubsystem::GetFriendsList() const
{
	TArray<FUWSocialPlayer> Result;
	for (const auto& Pair : KnownPlayers)
	{
		if (Pair.Value.Relationship == EUWSocialRelationship::Friend)
		{
			Result.Add(Pair.Value);
		}
	}
	return Result;
}

TArray<FUWSocialPlayer> UUWSocialSubsystem::GetOnlineFriends() const
{
	TArray<FUWSocialPlayer> Result;
	for (const auto& Pair : KnownPlayers)
	{
		if (Pair.Value.Relationship == EUWSocialRelationship::Friend &&
			Pair.Value.OnlineStatus != EUWOnlineStatus::Offline &&
			Pair.Value.OnlineStatus != EUWOnlineStatus::Invisible)
		{
			Result.Add(Pair.Value);
		}
	}
	return Result;
}

TArray<FUWSocialPlayer> UUWSocialSubsystem::GetPendingFriendRequests() const
{
	TArray<FUWSocialPlayer> Result;
	for (const auto& Pair : KnownPlayers)
	{
		if (Pair.Value.Relationship == EUWSocialRelationship::Pending)
		{
			Result.Add(Pair.Value);
		}
	}
	return Result;
}

bool UUWSocialSubsystem::IsFriend(const FString& PlayerID) const
{
	return GetRelationship(PlayerID) == EUWSocialRelationship::Friend;
}

// ========================================================================
// Block / Mute
// ========================================================================

bool UUWSocialSubsystem::BlockPlayer(const FString& PlayerID)
{
	if (PlayerID.IsEmpty())
	{
		return false;
	}

	// If friend, remove friendship first
	if (IsFriend(PlayerID))
	{
		RemoveFriend(PlayerID);
	}

	SetRelationship(PlayerID, EUWSocialRelationship::Blocked);
	UE_LOG(LogUWSocial, Log, TEXT("Blocked player %s"), *PlayerID);
	return true;
}

bool UUWSocialSubsystem::UnblockPlayer(const FString& PlayerID)
{
	if (GetRelationship(PlayerID) != EUWSocialRelationship::Blocked)
	{
		return false;
	}

	SetRelationship(PlayerID, EUWSocialRelationship::None);
	UE_LOG(LogUWSocial, Log, TEXT("Unblocked player %s"), *PlayerID);
	return true;
}

bool UUWSocialSubsystem::MutePlayer(const FString& PlayerID)
{
	if (PlayerID.IsEmpty())
	{
		return false;
	}

	SetRelationship(PlayerID, EUWSocialRelationship::Muted);
	UE_LOG(LogUWSocial, Log, TEXT("Muted player %s"), *PlayerID);
	return true;
}

bool UUWSocialSubsystem::UnmutePlayer(const FString& PlayerID)
{
	if (GetRelationship(PlayerID) != EUWSocialRelationship::Muted)
	{
		return false;
	}

	SetRelationship(PlayerID, EUWSocialRelationship::None);
	UE_LOG(LogUWSocial, Log, TEXT("Unmuted player %s"), *PlayerID);
	return true;
}

bool UUWSocialSubsystem::IsBlocked(const FString& PlayerID) const
{
	return GetRelationship(PlayerID) == EUWSocialRelationship::Blocked;
}

bool UUWSocialSubsystem::IsMuted(const FString& PlayerID) const
{
	return GetRelationship(PlayerID) == EUWSocialRelationship::Muted;
}

TArray<FUWSocialPlayer> UUWSocialSubsystem::GetBlockedPlayers() const
{
	TArray<FUWSocialPlayer> Result;
	for (const auto& Pair : KnownPlayers)
	{
		if (Pair.Value.Relationship == EUWSocialRelationship::Blocked)
		{
			Result.Add(Pair.Value);
		}
	}
	return Result;
}

// ========================================================================
// Presence
// ========================================================================

void UUWSocialSubsystem::SetOnlineStatus(EUWOnlineStatus Status)
{
	LocalStatus = Status;
	UE_LOG(LogUWSocial, Log, TEXT("Set online status to %d"), static_cast<int32>(Status));
}

void UUWSocialSubsystem::SetStatusMessage(const FString& Message)
{
	LocalStatusMessage = Message;
}

EUWSocialRelationship UUWSocialSubsystem::GetRelationship(const FString& PlayerID) const
{
	const FUWSocialPlayer* Player = KnownPlayers.Find(PlayerID);
	return Player ? Player->Relationship : EUWSocialRelationship::None;
}

bool UUWSocialSubsystem::GetPlayerInfo(const FString& PlayerID, FUWSocialPlayer& OutPlayer) const
{
	const FUWSocialPlayer* Player = KnownPlayers.Find(PlayerID);
	if (!Player)
	{
		return false;
	}

	OutPlayer = *Player;
	return true;
}

// ========================================================================
// Notifications
// ========================================================================

TArray<FUWSocialNotification> UUWSocialSubsystem::GetUnreadNotifications() const
{
	TArray<FUWSocialNotification> Result;
	for (const FUWSocialNotification& Notif : Notifications)
	{
		if (!Notif.bRead)
		{
			Result.Add(Notif);
		}
	}
	return Result;
}

void UUWSocialSubsystem::MarkNotificationRead(const FString& NotificationID)
{
	for (FUWSocialNotification& Notif : Notifications)
	{
		if (Notif.NotificationID == NotificationID)
		{
			Notif.bRead = true;
			return;
		}
	}
}

void UUWSocialSubsystem::ClearAllNotifications()
{
	Notifications.Empty();
}

// ========================================================================
// Privacy
// ========================================================================

void UUWSocialSubsystem::SetPrivacyLevel(EUWPrivacyLevel Level)
{
	CurrentPrivacyLevel = Level;
}

EUWPrivacyLevel UUWSocialSubsystem::GetPrivacyLevel() const
{
	return CurrentPrivacyLevel;
}

// ========================================================================
// Internal
// ========================================================================

void UUWSocialSubsystem::SetRelationship(const FString& PlayerID, EUWSocialRelationship NewRelationship)
{
	FUWSocialPlayer& Player = KnownPlayers.FindOrAdd(PlayerID);
	const EUWSocialRelationship OldRelationship = Player.Relationship;

	if (Player.PlayerID.IsEmpty())
	{
		Player.PlayerID = PlayerID;
	}

	Player.Relationship = NewRelationship;

	if (OldRelationship != NewRelationship)
	{
		OnRelationshipChanged.Broadcast(PlayerID, NewRelationship);
	}
}

void UUWSocialSubsystem::AddNotification(const FUWSocialPlayer& FromPlayer, const FText& Message)
{
	FUWSocialNotification Notif;
	Notif.NotificationID = GenerateNotificationID();
	Notif.FromPlayer = FromPlayer;
	Notif.Message = Message;
	Notif.Timestamp = FDateTime::UtcNow();
	Notif.bRead = false;

	Notifications.Add(Notif);

	// Cap notification count
	const int32 MaxNotifications = 100;
	if (Notifications.Num() > MaxNotifications)
	{
		Notifications.RemoveAt(0, Notifications.Num() - MaxNotifications);
	}
}

FString UUWSocialSubsystem::GenerateNotificationID() const
{
	return FGuid::NewGuid().ToString(EGuidFormats::Short);
}
