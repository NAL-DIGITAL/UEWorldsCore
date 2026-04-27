// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "Social/UWChatTypes.h"
#include "UWChatSubsystem.generated.h"

/**
 * UWChatSubsystem - Manages text chat channels, messaging, and chat history.
 * Supports multiple channels (global, world, group, whisper, team) with rate limiting
 * and moderation integration.
 */
UCLASS()
class UWSOCIAL_API UUWChatSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Get subsystem from world context */
	UFUNCTION(BlueprintPure, Category = "UW Social|Chat", meta = (WorldContext = "WorldContextObject"))
	static UUWChatSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Channel Management ==========

	/** Join a chat channel */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Chat")
	void JoinChannel(EUWChatChannel Channel);

	/** Leave a chat channel */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Chat")
	void LeaveChannel(EUWChatChannel Channel);

	/** Check if currently in a channel */
	UFUNCTION(BlueprintPure, Category = "UW Social|Chat")
	bool IsInChannel(EUWChatChannel Channel) const;

	/** Get all channels currently joined */
	UFUNCTION(BlueprintPure, Category = "UW Social|Chat")
	TArray<EUWChatChannel> GetJoinedChannels() const;

	// ========== Messaging ==========

	/** Send a message to a channel */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Chat")
	bool SendMessage(EUWChatChannel Channel, const FString& Body);

	/** Send a whisper to a specific player */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Chat")
	bool SendWhisper(const FString& TargetPlayerID, const FString& Body);

	/** Get chat history for a channel */
	UFUNCTION(BlueprintPure, Category = "UW Social|Chat")
	TArray<FUWChatMessage> GetChannelHistory(EUWChatChannel Channel, int32 MaxMessages = 50) const;

	/** Clear chat history for a channel */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Chat")
	void ClearChannelHistory(EUWChatChannel Channel);

	// ========== Configuration ==========

	/** Get channel configuration */
	UFUNCTION(BlueprintPure, Category = "UW Social|Chat")
	FUWChatChannelConfig GetChannelConfig(EUWChatChannel Channel) const;

	/** Set channel configuration */
	UFUNCTION(BlueprintCallable, Category = "UW Social|Chat")
	void SetChannelConfig(EUWChatChannel Channel, const FUWChatChannelConfig& Config);

	// ========== Events ==========

	/** Fired when a new chat message is received */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Chat|Events")
	FUWOnChatMessageReceived OnChatMessageReceived;

	/** Fired when a channel join completes */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Chat|Events")
	FUWOnChatChannelJoined OnChatChannelJoined;

	/** Fired when a channel is left */
	UPROPERTY(BlueprintAssignable, Category = "UW Social|Chat|Events")
	FUWOnChatChannelLeft OnChatChannelLeft;

	// ========== Internal ==========

	/** Receive a message from the network layer (called by replication or server) */
	void ReceiveMessage(const FUWChatMessage& Message);

protected:
	/** Channels currently joined */
	UPROPERTY()
	TSet<EUWChatChannel> JoinedChannels;

	/** Per-channel message history */
	TMap<EUWChatChannel, TArray<FUWChatMessage>> ChannelHistory;

	/** Per-channel configuration */
	TMap<EUWChatChannel, FUWChatChannelConfig> ChannelConfigs;

	/** Last send time per channel (for rate limiting) */
	TMap<EUWChatChannel, double> LastSendTimes;

	/** Maximum stored messages per channel */
	int32 MaxHistoryPerChannel = 200;

	/** Listener handle for cross-client chat messages */
	FUWMessageListenerHandle ChatMessageHandle;

	/** Check rate limit for a channel */
	bool IsRateLimited(EUWChatChannel Channel) const;

	/** Initialize default channel configurations */
	void InitializeDefaultConfigs();

	/** Generate a unique message ID */
	FString GenerateMessageID() const;
};
