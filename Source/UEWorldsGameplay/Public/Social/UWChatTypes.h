// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWChatTypes.generated.h"

/** Chat channel type */
UENUM(BlueprintType)
enum class EUWChatChannel : uint8
{
	Global     UMETA(DisplayName = "Global"),
	World      UMETA(DisplayName = "World"),
	Group      UMETA(DisplayName = "Group"),
	Whisper    UMETA(DisplayName = "Whisper"),
	System     UMETA(DisplayName = "System"),
	Team       UMETA(DisplayName = "Team")
};

/** Priority/style of a chat message */
UENUM(BlueprintType)
enum class EUWChatMessageType : uint8
{
	Normal     UMETA(DisplayName = "Normal"),
	Emote      UMETA(DisplayName = "Emote"),
	System     UMETA(DisplayName = "System"),
	Warning    UMETA(DisplayName = "Warning"),
	Admin      UMETA(DisplayName = "Admin")
};

/**
 * A single chat message in the UW chat system.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWChatMessage
{
	GENERATED_BODY()

	/** Unique message ID */
	UPROPERTY(BlueprintReadOnly, Category = "UW Chat")
	FString MessageID;

	/** Channel this message belongs to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	EUWChatChannel Channel = EUWChatChannel::Global;

	/** Message type (normal, emote, system, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	EUWChatMessageType MessageType = EUWChatMessageType::Normal;

	/** Sender player ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	FString SenderID;

	/** Sender display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	FString SenderDisplayName;

	/** Message body text */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	FString Body;

	/** Target player ID for whispers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	FString TargetID;

	/** Timestamp of the message */
	UPROPERTY(BlueprintReadOnly, Category = "UW Chat")
	FDateTime Timestamp;

	/** Tags attached to this message (e.g., moderation flags) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	FGameplayTagContainer MessageTags;
};

/**
 * Chat channel configuration.
 */
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWChatChannelConfig
{
	GENERATED_BODY()

	/** Channel type */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	EUWChatChannel Channel = EUWChatChannel::Global;

	/** Display name for the channel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	FText DisplayName;

	/** Color for messages in this channel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	FLinearColor ChannelColor = FLinearColor::White;

	/** Maximum message length for this channel */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat", meta = (ClampMin = "1", ClampMax = "2000"))
	int32 MaxMessageLength = 500;

	/** Minimum seconds between messages (rate limiting) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat", meta = (ClampMin = "0.0"))
	float RateLimitSeconds = 0.5f;

	/** Whether this channel is enabled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Chat")
	bool bEnabled = true;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnChatMessageReceived, const FUWChatMessage&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnChatChannelJoined, EUWChatChannel, Channel, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnChatChannelLeft, EUWChatChannel, Channel);
