// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWInstanceTypes.h"
#include "UWInstanceSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInstanceCreated, const FUWInstanceInfo&, Instance);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnInstanceJoinResult, EUWInstanceJoinResult, Result, const FUWInstanceInfo&, Instance);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnInstanceLeft);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInstanceUpdated, const FUWInstanceInfo&, Instance);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerJoinedInstance, const FUWPlayerProfile&, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerLeftInstance, const FString&, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInstanceInviteReceived, const FUWInstanceInvite&, Invite);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnInstancesFound, const TArray<FUWInstanceInfo>&, Instances);

/**
 * Instance subsystem - manages world instances and joining
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWInstanceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Current Instance ---

	// Get current instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	FUWInstanceInfo GetCurrentInstance() const { return CurrentInstance; }

	// Is in instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool IsInInstance() const { return !CurrentInstance.InstanceID.IsEmpty(); }

	// Is instance owner
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool IsInstanceOwner() const;

	// Get players in instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	TArray<FUWPlayerProfile> GetPlayersInInstance() const { return CurrentInstance.Players; }

	// --- Creating Instances ---

	// Create new instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool CreateInstance(const FUWInstanceCreateParams& Params);

	// Can create instance (check world requirements, permissions)
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool CanCreateInstance(const FString& WorldID) const;

	// --- Joining Instances ---

	// Join specific instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool JoinInstance(const FString& InstanceID);

	// Join or create instance for world
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool JoinOrCreateInstance(const FString& WorldID, EUWInstancePrivacy PreferredPrivacy = EUWInstancePrivacy::Public);

	// Join friend's instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool JoinFriend(const FString& FriendID);

	// Can join instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	EUWInstanceJoinResult CanJoinInstance(const FUWInstanceInfo& Instance) const;

	// Leave current instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	void LeaveInstance();

	// --- Instance Discovery ---

	// Search for instances
	UFUNCTION(BlueprintCallable, Category = "Instance")
	void SearchInstances(const FUWInstanceSearchFilter& Filter);

	// Get public instances for world
	UFUNCTION(BlueprintCallable, Category = "Instance")
	TArray<FUWInstanceInfo> GetPublicInstances(const FString& WorldID) const;

	// Get instances with friends
	UFUNCTION(BlueprintCallable, Category = "Instance")
	TArray<FUWInstanceInfo> GetInstancesWithFriends() const;

	// Get friend locations (which instances they're in)
	UFUNCTION(BlueprintCallable, Category = "Instance")
	TArray<FUWInstanceInfo> GetFriendLocations() const;

	// --- Instance Management ---

	// Set instance privacy (owner only)
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool SetInstancePrivacy(EUWInstancePrivacy Privacy);

	// Set instance max players (owner only)
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool SetInstanceMaxPlayers(int32 MaxPlayers);

	// Transfer instance ownership
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool TransferInstanceOwnership(const FString& NewOwnerID);

	// Close instance (owner only)
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool CloseInstance();

	// --- Invites ---

	// Invite player to current instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool InviteToInstance(const FString& PlayerID, const FString& Message = TEXT(""));

	// Can invite to current instance
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool CanInviteToInstance() const;

	// Accept instance invite
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool AcceptInvite(const FString& InviteID);

	// Decline instance invite
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool DeclineInvite(const FString& InviteID);

	// Get pending invites
	UFUNCTION(BlueprintCallable, Category = "Instance")
	TArray<FUWInstanceInvite> GetPendingInvites() const { return PendingInvites; }

	// --- Moderation ---

	// Kick player from instance (owner/moderator)
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool KickPlayer(const FString& PlayerID);

	// Ban player from instance (owner)
	UFUNCTION(BlueprintCallable, Category = "Instance")
	bool BanPlayerFromInstance(const FString& PlayerID);

	// Get banned players
	UFUNCTION(BlueprintCallable, Category = "Instance")
	TArray<FString> GetBannedPlayers() const { return BannedFromInstance; }

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Instance|Events")
	FOnInstanceCreated OnInstanceCreated;

	UPROPERTY(BlueprintAssignable, Category = "Instance|Events")
	FOnInstanceJoinResult OnInstanceJoinResult;

	UPROPERTY(BlueprintAssignable, Category = "Instance|Events")
	FOnInstanceLeft OnInstanceLeft;

	UPROPERTY(BlueprintAssignable, Category = "Instance|Events")
	FOnInstanceUpdated OnInstanceUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Instance|Events")
	FOnPlayerJoinedInstance OnPlayerJoinedInstance;

	UPROPERTY(BlueprintAssignable, Category = "Instance|Events")
	FOnPlayerLeftInstance OnPlayerLeftInstance;

	UPROPERTY(BlueprintAssignable, Category = "Instance|Events")
	FOnInstanceInviteReceived OnInstanceInviteReceived;

	UPROPERTY(BlueprintAssignable, Category = "Instance|Events")
	FOnInstancesFound OnInstancesFound;

protected:
	// Current instance
	UPROPERTY()
	FUWInstanceInfo CurrentInstance;

	// Cached instance list
	UPROPERTY()
	TArray<FUWInstanceInfo> CachedInstances;

	// Pending invites
	UPROPERTY()
	TArray<FUWInstanceInvite> PendingInvites;

	// Invited players to current instance
	UPROPERTY()
	TArray<FString> InvitedPlayers;

	// Banned players from current instance
	UPROPERTY()
	TArray<FString> BannedFromInstance;

	// Local player ID
	FString GetLocalPlayerID() const;

	// Handle server instance update
	void HandleInstanceUpdate(const FUWInstanceInfo& Instance);

	// Handle player join
	void HandlePlayerJoined(const FUWPlayerProfile& Player);

	// Handle player leave
	void HandlePlayerLeft(const FString& PlayerID);

	// Handle incoming invite
	void HandleIncomingInvite(const FUWInstanceInvite& Invite);

	// Clean up expired invites
	void CleanupExpiredInvites();

	// Timer for periodic updates
	FTimerHandle UpdateTimerHandle;
};
