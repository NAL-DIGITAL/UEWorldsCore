// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWSocialTypes.h"
#include "UWSocialSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFriendRequestReceived, const FUWFriendRequest&, Request);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFriendAdded, const FUWFriendData&, Friend);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFriendRemoved, const FString&, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnFriendStatusChanged, const FUWFriendData&, Friend);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerBlocked, const FUWBlockedPlayer&, BlockedPlayer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerUnblocked, const FString&, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWInviteReceived, const FUWInvite&, Invite);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPartyUpdated, const FUWPartyData&, Party);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPartyLeft);

/**
 * Social subsystem - manages friends, blocks, party, and invites
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWSocialSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Profile ---

	// Get local player profile
	UFUNCTION(BlueprintCallable, Category = "Social|Profile")
	FUWPlayerProfile GetLocalProfile() const { return LocalProfile; }

	// Set local player profile
	UFUNCTION(BlueprintCallable, Category = "Social|Profile")
	void SetLocalProfile(const FUWPlayerProfile& Profile);

	// Update online status
	UFUNCTION(BlueprintCallable, Category = "Social|Profile")
	void SetOnlineStatus(EUWOnlineStatus Status);

	// Update current world
	UFUNCTION(BlueprintCallable, Category = "Social|Profile")
	void SetCurrentWorld(const FString& WorldID, const FString& WorldName);

	// Get player profile by ID (async - returns cached if available)
	UFUNCTION(BlueprintCallable, Category = "Social|Profile")
	bool GetPlayerProfile(const FString& PlayerID, FUWPlayerProfile& OutProfile) const;

	// --- Friends ---

	// Get all friends
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	TArray<FUWFriendData> GetFriends() const { return Friends; }

	// Get online friends
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	TArray<FUWFriendData> GetOnlineFriends() const;

	// Get friends in specific world
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	TArray<FUWFriendData> GetFriendsInWorld(const FString& WorldID) const;

	// Get best friends
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	TArray<FUWFriendData> GetBestFriends() const;

	// Get favorite friends
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	TArray<FUWFriendData> GetFavoriteFriends() const;

	// Check if player is friend
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool IsFriend(const FString& PlayerID) const;

	// Check if player is best friend
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool IsBestFriend(const FString& PlayerID) const;

	// Get relationship with player
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	EUWRelationshipType GetRelationship(const FString& PlayerID) const;

	// Send friend request
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool SendFriendRequest(const FString& PlayerID, const FString& Message = TEXT(""));

	// Get pending friend requests (incoming)
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	TArray<FUWFriendRequest> GetIncomingFriendRequests() const { return IncomingRequests; }

	// Get sent friend requests (outgoing)
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	TArray<FUWFriendRequest> GetOutgoingFriendRequests() const { return OutgoingRequests; }

	// Accept friend request
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool AcceptFriendRequest(const FString& RequestID);

	// Decline friend request
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool DeclineFriendRequest(const FString& RequestID);

	// Cancel outgoing friend request
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool CancelFriendRequest(const FString& RequestID);

	// Remove friend
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool RemoveFriend(const FString& PlayerID);

	// Set friend as best friend
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool SetBestFriend(const FString& PlayerID, bool bBestFriend);

	// Set friend as favorite
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool SetFriendFavorite(const FString& PlayerID, bool bFavorite);

	// Set friend nickname
	UFUNCTION(BlueprintCallable, Category = "Social|Friends")
	bool SetFriendNickname(const FString& PlayerID, const FString& Nickname);

	// --- Blocking ---

	// Get blocked players
	UFUNCTION(BlueprintCallable, Category = "Social|Block")
	TArray<FUWBlockedPlayer> GetBlockedPlayers() const { return BlockedPlayers; }

	// Check if player is blocked
	UFUNCTION(BlueprintCallable, Category = "Social|Block")
	bool IsPlayerBlocked(const FString& PlayerID) const;

	// Block player
	UFUNCTION(BlueprintCallable, Category = "Social|Block")
	bool BlockPlayer(const FString& PlayerID, const FString& Reason = TEXT(""));

	// Unblock player
	UFUNCTION(BlueprintCallable, Category = "Social|Block")
	bool UnblockPlayer(const FString& PlayerID);

	// --- Privacy ---

	// Get privacy settings
	UFUNCTION(BlueprintCallable, Category = "Social|Privacy")
	FUWPrivacySettings GetPrivacySettings() const { return PrivacySettings; }

	// Set privacy settings
	UFUNCTION(BlueprintCallable, Category = "Social|Privacy")
	void SetPrivacySettings(const FUWPrivacySettings& Settings);

	// Check if action is allowed for player based on privacy
	UFUNCTION(BlueprintCallable, Category = "Social|Privacy")
	bool IsActionAllowed(const FString& PlayerID, EUWPrivacySetting Setting) const;

	// --- Party ---

	// Get current party
	UFUNCTION(BlueprintCallable, Category = "Social|Party")
	FUWPartyData GetParty() const { return CurrentParty; }

	// Is in party
	UFUNCTION(BlueprintCallable, Category = "Social|Party")
	bool IsInParty() const { return !CurrentParty.PartyID.IsEmpty(); }

	// Is party leader
	UFUNCTION(BlueprintCallable, Category = "Social|Party")
	bool IsPartyLeader() const;

	// Create party
	UFUNCTION(BlueprintCallable, Category = "Social|Party")
	bool CreateParty(int32 MaxSize = 8, bool bPublic = false);

	// Leave party
	UFUNCTION(BlueprintCallable, Category = "Social|Party")
	bool LeaveParty();

	// Invite to party
	UFUNCTION(BlueprintCallable, Category = "Social|Party")
	bool InviteToParty(const FString& PlayerID);

	// Kick from party (leader only)
	UFUNCTION(BlueprintCallable, Category = "Social|Party")
	bool KickFromParty(const FString& PlayerID);

	// Transfer party leadership
	UFUNCTION(BlueprintCallable, Category = "Social|Party")
	bool TransferPartyLeadership(const FString& PlayerID);

	// Set party public/private
	UFUNCTION(BlueprintCallable, Category = "Social|Party")
	bool SetPartyPublic(bool bPublic);

	// --- Invites ---

	// Get pending invites
	UFUNCTION(BlueprintCallable, Category = "Social|Invites")
	TArray<FUWInvite> GetPendingInvites() const { return PendingInvites; }

	// Send invite
	UFUNCTION(BlueprintCallable, Category = "Social|Invites")
	bool SendInvite(const FString& PlayerID, EUWInviteType Type, const FString& TargetID, const FString& Message = TEXT(""));

	// Accept invite
	UFUNCTION(BlueprintCallable, Category = "Social|Invites")
	bool AcceptInvite(const FString& InviteID);

	// Decline invite
	UFUNCTION(BlueprintCallable, Category = "Social|Invites")
	bool DeclineInvite(const FString& InviteID);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Social|Events")
	FOnFriendRequestReceived OnFriendRequestReceived;

	UPROPERTY(BlueprintAssignable, Category = "Social|Events")
	FOnFriendAdded OnFriendAdded;

	UPROPERTY(BlueprintAssignable, Category = "Social|Events")
	FUWFriendRemoved OnFriendRemoved;

	UPROPERTY(BlueprintAssignable, Category = "Social|Events")
	FOnFriendStatusChanged OnFriendStatusChanged;

	UPROPERTY(BlueprintAssignable, Category = "Social|Events")
	FOnPlayerBlocked OnPlayerBlocked;

	UPROPERTY(BlueprintAssignable, Category = "Social|Events")
	FOnPlayerUnblocked OnPlayerUnblocked;

	UPROPERTY(BlueprintAssignable, Category = "Social|Events")
	FUWInviteReceived OnInviteReceived;

	UPROPERTY(BlueprintAssignable, Category = "Social|Events")
	FOnPartyUpdated OnPartyUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Social|Events")
	FOnPartyLeft OnPartyLeft;

protected:
	// Local player profile
	UPROPERTY()
	FUWPlayerProfile LocalProfile;

	// Friends list
	UPROPERTY()
	TArray<FUWFriendData> Friends;

	// Incoming friend requests
	UPROPERTY()
	TArray<FUWFriendRequest> IncomingRequests;

	// Outgoing friend requests
	UPROPERTY()
	TArray<FUWFriendRequest> OutgoingRequests;

	// Blocked players
	UPROPERTY()
	TArray<FUWBlockedPlayer> BlockedPlayers;

	// Privacy settings
	UPROPERTY()
	FUWPrivacySettings PrivacySettings;

	// Current party
	UPROPERTY()
	FUWPartyData CurrentParty;

	// Pending invites
	UPROPERTY()
	TArray<FUWInvite> PendingInvites;

	// Cached player profiles
	UPROPERTY()
	TMap<FString, FUWPlayerProfile> ProfileCache;

	// Find friend by ID
	FUWFriendData* FindFriend(const FString& PlayerID);
	const FUWFriendData* FindFriend(const FString& PlayerID) const;

	// Internal add friend
	void AddFriend(const FUWFriendData& FriendData);

	// Handle incoming friend request (from server)
	void HandleIncomingFriendRequest(const FUWFriendRequest& Request);

	// Handle friend status update (from server)
	void HandleFriendStatusUpdate(const FString& PlayerID, EUWOnlineStatus Status, const FString& WorldID, const FString& WorldName);

	// Handle incoming invite (from server)
	void HandleIncomingInvite(const FUWInvite& Invite);

	// Handle party update (from server)
	void HandlePartyUpdate(const FUWPartyData& Party);

	// Clean up expired invites
	void CleanupExpiredInvites();

	// Timer handle for periodic cleanup
	FTimerHandle CleanupTimerHandle;
};
