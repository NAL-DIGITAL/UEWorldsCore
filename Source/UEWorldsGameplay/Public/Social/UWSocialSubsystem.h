// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Social/UWSocialTypes.h"
#include "UWSocialSubsystem.generated.h"

/**
 * UWSocialSubsystem - Core social system managing friends, blocking, muting,
 * online presence, and social notifications.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWSocialSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Get subsystem from world context */
	UFUNCTION(BlueprintPure, Category = "UW Social", meta = (WorldContext = "WorldContextObject"))
	static UUWSocialSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Friend Management ==========

	/** Send a friend request to a player */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Friends")
	bool SendFriendRequest(const FString& PlayerID);

	/** Accept an incoming friend request */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Friends")
	bool AcceptFriendRequest(const FString& PlayerID);

	/** Decline an incoming friend request */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Friends")
	bool DeclineFriendRequest(const FString& PlayerID);

	/** Remove a friend */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Friends")
	bool RemoveFriend(const FString& PlayerID);

	/** Get all friends */
	UFUNCTION(BlueprintPure, Category = "UW Social|Friends")
	TArray<FUWSocialPlayer> GetFriendsList() const;

	/** Get online friends only */
	UFUNCTION(BlueprintPure, Category = "UW Social|Friends")
	TArray<FUWSocialPlayer> GetOnlineFriends() const;

	/** Get pending friend requests (incoming) */
	UFUNCTION(BlueprintPure, Category = "UW Social|Friends")
	TArray<FUWSocialPlayer> GetPendingFriendRequests() const;

	/** Check if a player is a friend */
	UFUNCTION(BlueprintPure, Category = "UW Social|Friends")
	bool IsFriend(const FString& PlayerID) const;

	// ========== Block / Mute ==========

	/** Block a player */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Block")
	bool BlockPlayer(const FString& PlayerID);

	/** Unblock a player */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Block")
	bool UnblockPlayer(const FString& PlayerID);

	/** Mute a player (voice/text) */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Block")
	bool MutePlayer(const FString& PlayerID);

	/** Unmute a player */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Block")
	bool UnmutePlayer(const FString& PlayerID);

	/** Check if a player is blocked */
	UFUNCTION(BlueprintPure, Category = "UW Social|Block")
	bool IsBlocked(const FString& PlayerID) const;

	/** Check if a player is muted */
	UFUNCTION(BlueprintPure, Category = "UW Social|Block")
	bool IsMuted(const FString& PlayerID) const;

	/** Get all blocked players */
	UFUNCTION(BlueprintPure, Category = "UW Social|Block")
	TArray<FUWSocialPlayer> GetBlockedPlayers() const;

	// ========== Presence ==========

	/** Set the local player's online status */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Presence")
	void SetOnlineStatus(EUWOnlineStatus Status);

	/** Set the local player's status message */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Presence")
	void SetStatusMessage(const FString& Message);

	/** Get the relationship with a player */
	UFUNCTION(BlueprintPure, Category = "UW Social|Query")
	EUWSocialRelationship GetRelationship(const FString& PlayerID) const;

	/** Look up a player by ID */
	UFUNCTION(BlueprintPure, Category = "UW Social|Query")
	bool GetPlayerInfo(const FString& PlayerID, FUWSocialPlayer& OutPlayer) const;

	// ========== Notifications ==========

	/** Get all unread notifications */
	UFUNCTION(BlueprintPure, Category = "UW Social|Notifications")
	TArray<FUWSocialNotification> GetUnreadNotifications() const;

	/** Mark a notification as read */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Notifications")
	void MarkNotificationRead(const FString& NotificationID);

	/** Clear all notifications */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Notifications")
	void ClearAllNotifications();

	// ========== Privacy ==========

	/** Set default privacy level */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Privacy")
	void SetPrivacyLevel(EUWPrivacyLevel Level);

	/** Get current privacy level */
	UFUNCTION(BlueprintPure, Category = "UW Social|Privacy")
	EUWPrivacyLevel GetPrivacyLevel() const;

	// ========== Events ==========

	/** Fired when a friend request is received */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Events")
	FUWOnFriendRequestReceived OnFriendRequestReceived;

	/** Fired when a friend is added */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Events")
	FUWOnFriendAdded OnFriendAdded;

	/** Fired when a friend is removed */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Events")
	FUWOnFriendRemoved OnFriendRemoved;

	/** Fired when a relationship changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Events")
	FUWOnRelationshipChanged OnRelationshipChanged;

	/** Fired when a player's status changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Events")
	FUWOnPlayerStatusChanged OnPlayerStatusChanged;

protected:
	/** All known players indexed by ID */
	UPROPERTY()
	TMap<FString, FUWSocialPlayer> KnownPlayers;

	/** Notifications */
	UPROPERTY()
	TArray<FUWSocialNotification> Notifications;

	/** Local player's current online status */
	EUWOnlineStatus LocalStatus = EUWOnlineStatus::Online;

	/** Local player's status message */
	FString LocalStatusMessage;

	/** Current privacy level */
	EUWPrivacyLevel CurrentPrivacyLevel = EUWPrivacyLevel::Public;

	/** Update a player's relationship and fire events */
	void SetRelationship(const FString& PlayerID, EUWSocialRelationship NewRelationship);

	/** Add a notification */
	void AddNotification(const FUWSocialPlayer& FromPlayer, const FText& Message);

	/** Generate a unique notification ID */
	FString GenerateNotificationID() const;
};
