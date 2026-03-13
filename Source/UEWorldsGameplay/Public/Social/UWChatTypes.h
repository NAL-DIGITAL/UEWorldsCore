// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWSocialTypes.h"
#include "UWChatTypes.generated.h"

// Chat channel types
UENUM(BlueprintType)
enum class EUWChatChannel : uint8
{
	Local,      // Proximity-based chat
	World,      // World-wide chat
	Party,      // Party members only
	Team,       // Team members only
	Whisper,    // Private message
	System,     // System messages
	Announce    // Announcements (admins/events)
};

// Message type
UENUM(BlueprintType)
enum class EUWMessageType : uint8
{
	Text,
	Emote,       // /me actions
	System,      // System notification
	Join,        // Player joined
	Leave,       // Player left
	Achievement  // Achievement unlocked
};

// Chat message
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWChatMessage
{
	GENERATED_BODY()

	// Unique message ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FString MessageID;

	// Channel this was sent on
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	EUWChatChannel Channel = EUWChatChannel::Local;

	// Message type
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	EUWMessageType MessageType = EUWMessageType::Text;

	// Sender info
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FString SenderID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FString SenderName;

	// Receiver ID (for whispers)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FString ReceiverID;

	// Message content
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FString Content;

	// Timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FDateTime Timestamp;

	// For local chat - sender location
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FVector SenderLocation;

	// Is from local player
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	bool bIsLocalPlayer = false;

	FUWChatMessage() : Timestamp(FDateTime::Now()), SenderLocation(FVector::ZeroVector) {}
};

// Chat room/conversation
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWChatConversation
{
	GENERATED_BODY()

	// Conversation ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FString ConversationID;

	// Other participant (for direct messages)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FUWPlayerProfile OtherParticipant;

	// Message history
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	TArray<FUWChatMessage> Messages;

	// Unread count
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	int32 UnreadCount = 0;

	// Is muted
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	bool bIsMuted = false;

	// Last activity
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FDateTime LastActivity;

	FUWChatConversation() : LastActivity(FDateTime::Now()) {}
};

// Chat settings
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWChatSettings
{
	GENERATED_BODY()

	// Enable local chat
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	bool bEnableLocalChat = true;

	// Enable world chat
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	bool bEnableWorldChat = true;

	// Enable whispers
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	bool bEnableWhispers = true;

	// Local chat range (in cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	float LocalChatRange = 2000.0f;

	// Who can whisper you
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	EUWPrivacySetting WhisperPrivacy = EUWPrivacySetting::Everyone;

	// Show timestamps
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	bool bShowTimestamps = true;

	// Enable profanity filter
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	bool bProfanityFilter = true;

	// Chat bubble duration (0 = disabled)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	float ChatBubbleDuration = 5.0f;

	// Max messages to keep in history
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	int32 MaxHistorySize = 100;
};

// Wrapper for TArray<FUWChatMessage> to use in TMap
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWChatMessageArray
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	TArray<FUWChatMessage> Messages;
};

// Quick chat phrase
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWQuickChatPhrase
{
	GENERATED_BODY()

	// Phrase ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FName PhraseID;

	// Display text
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FText DisplayText;

	// Category
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FName Category;

	// Keybind
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Chat")
	FKey Keybind;
};
