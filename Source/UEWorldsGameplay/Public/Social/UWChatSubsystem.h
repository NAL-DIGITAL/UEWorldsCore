// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWChatTypes.h"
#include "UWChatSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnChatMessageReceived, const FUWChatMessage&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnConversationUpdated, const FString&, ConversationID, const FUWChatConversation&, Conversation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnUnreadCountChanged, int32, TotalUnread);

/**
 * Chat subsystem - manages text chat across all channels
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWChatSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Sending Messages ---

	// Send local chat message (proximity based)
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool SendLocalMessage(const FString& Content, FVector Location);

	// Send world chat message
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool SendWorldMessage(const FString& Content);

	// Send party chat message
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool SendPartyMessage(const FString& Content);

	// Send team chat message
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool SendTeamMessage(const FString& Content);

	// Send whisper (private message)
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool SendWhisper(const FString& ReceiverID, const FString& Content);

	// Send emote action (/me)
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool SendEmoteAction(const FString& Action, EUWChatChannel Channel = EUWChatChannel::Local);

	// Send quick chat phrase
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool SendQuickChat(FName PhraseID, EUWChatChannel Channel = EUWChatChannel::Local);

	// --- Receiving Messages ---

	// Get recent messages from channel
	UFUNCTION(BlueprintCallable, Category = "Chat")
	TArray<FUWChatMessage> GetRecentMessages(EUWChatChannel Channel, int32 Count = 50) const;

	// Get conversation with player
	UFUNCTION(BlueprintCallable, Category = "Chat")
	FUWChatConversation GetConversation(const FString& PlayerID) const;

	// Get all conversations
	UFUNCTION(BlueprintCallable, Category = "Chat")
	TArray<FUWChatConversation> GetAllConversations() const;

	// Get total unread message count
	UFUNCTION(BlueprintCallable, Category = "Chat")
	int32 GetTotalUnreadCount() const;

	// Mark conversation as read
	UFUNCTION(BlueprintCallable, Category = "Chat")
	void MarkConversationRead(const FString& ConversationID);

	// Mark channel as read
	UFUNCTION(BlueprintCallable, Category = "Chat")
	void MarkChannelRead(EUWChatChannel Channel);

	// --- Settings ---

	// Get chat settings
	UFUNCTION(BlueprintCallable, Category = "Chat")
	FUWChatSettings GetChatSettings() const { return ChatSettings; }

	// Set chat settings
	UFUNCTION(BlueprintCallable, Category = "Chat")
	void SetChatSettings(const FUWChatSettings& Settings);

	// Mute player
	UFUNCTION(BlueprintCallable, Category = "Chat")
	void MutePlayer(const FString& PlayerID);

	// Unmute player
	UFUNCTION(BlueprintCallable, Category = "Chat")
	void UnmutePlayer(const FString& PlayerID);

	// Is player muted
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool IsPlayerMuted(const FString& PlayerID) const;

	// Mute channel
	UFUNCTION(BlueprintCallable, Category = "Chat")
	void MuteChannel(EUWChatChannel Channel);

	// Unmute channel
	UFUNCTION(BlueprintCallable, Category = "Chat")
	void UnmuteChannel(EUWChatChannel Channel);

	// Is channel muted
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool IsChannelMuted(EUWChatChannel Channel) const;

	// --- Quick Chat ---

	// Get quick chat phrases
	UFUNCTION(BlueprintCallable, Category = "Chat")
	TArray<FUWQuickChatPhrase> GetQuickChatPhrases() const { return QuickChatPhrases; }

	// Get phrases by category
	UFUNCTION(BlueprintCallable, Category = "Chat")
	TArray<FUWQuickChatPhrase> GetQuickChatByCategory(FName Category) const;

	// --- Moderation ---

	// Report message
	UFUNCTION(BlueprintCallable, Category = "Chat")
	bool ReportMessage(const FString& MessageID, const FString& Reason);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Chat|Events")
	FOnChatMessageReceived OnChatMessageReceived;

	UPROPERTY(BlueprintAssignable, Category = "Chat|Events")
	FOnConversationUpdated OnConversationUpdated;

	UPROPERTY(BlueprintAssignable, Category = "Chat|Events")
	FOnUnreadCountChanged OnUnreadCountChanged;

	// --- Internal (called from network) ---

	// Handle incoming message from server
	void HandleIncomingMessage(const FUWChatMessage& Message);

protected:
	// Chat settings
	UPROPERTY()
	FUWChatSettings ChatSettings;

	// Channel message history
	UPROPERTY()
	TMap<EUWChatChannel, FUWChatMessageArray> ChannelHistory;

	// Whisper conversations
	UPROPERTY()
	TMap<FString, FUWChatConversation> Conversations;

	// Muted players
	UPROPERTY()
	TSet<FString> MutedPlayers;

	// Muted channels
	UPROPERTY()
	TSet<EUWChatChannel> MutedChannels;

	// Quick chat phrases
	UPROPERTY()
	TArray<FUWQuickChatPhrase> QuickChatPhrases;

	// Unread counts per channel
	UPROPERTY()
	TMap<EUWChatChannel, int32> ChannelUnreadCounts;

	// Helper: create message
	FUWChatMessage CreateMessage(EUWChatChannel Channel, const FString& Content, EUWMessageType Type = EUWMessageType::Text);

	// Helper: add message to history
	void AddMessageToHistory(const FUWChatMessage& Message);

	// Helper: filter profanity
	FString FilterProfanity(const FString& Content) const;

	// Helper: check if message passes filters
	bool ShouldShowMessage(const FUWChatMessage& Message) const;

	// Update total unread count
	void UpdateUnreadCount();

	// Initialize default quick chat phrases
	void InitializeQuickChat();
};
