// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWChatSubsystem.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "UWSocial.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

UUWChatSubsystem* UUWChatSubsystem::Get(const UObject* WorldContextObject)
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

	return GI->GetSubsystem<UUWChatSubsystem>();
}

void UUWChatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	InitializeDefaultConfigs();

	// Listen for chat messages from other clients via GameplayMessage system
	if (UUWGameplayMessageSubsystem* MsgSys = UUWGameplayMessageSubsystem::Get(GetGameInstance()))
	{
		FGameplayTag ChatChannel = FGameplayTag::RequestGameplayTag(FName("UW.Chat"), false);
		if (ChatChannel.IsValid())
		{
			ChatMessageHandle = MsgSys->ListenForMessage(ChatChannel,
				[this](FGameplayTag InChannel, const FUWGameplayMessage& Msg)
				{
					// Reconstruct chat message from gameplay message metadata
					const FString* Body = Msg.Metadata.Find(FName("Body"));
					const FString* SenderID = Msg.Metadata.Find(FName("SenderID"));
					const FString* SenderName = Msg.Metadata.Find(FName("SenderName"));
					const FString* MessageID = Msg.Metadata.Find(FName("MessageID"));
					if (!Body || !SenderID)
					{
						return;
					}

					// Deduplicate: skip if we already have this message locally
					const EUWChatChannel Channel = static_cast<EUWChatChannel>(Msg.IntValue);
					const TArray<FUWChatMessage>* History = ChannelHistory.Find(Channel);
					if (History && MessageID)
					{
						for (const FUWChatMessage& Existing : *History)
						{
							if (Existing.MessageID == *MessageID)
							{
								return; // Already received (local echo)
							}
						}
					}

					FUWChatMessage ChatMsg;
					ChatMsg.MessageID = MessageID ? *MessageID : FGuid::NewGuid().ToString();
					ChatMsg.Channel = Channel;
					ChatMsg.MessageType = EUWChatMessageType::Normal;
					ChatMsg.Body = *Body;
					ChatMsg.SenderID = *SenderID;
					ChatMsg.SenderDisplayName = SenderName ? *SenderName : TEXT("Unknown");
					ChatMsg.Timestamp = FDateTime::UtcNow();

					ReceiveMessage(ChatMsg);
				});
		}
	}

	UE_LOG(LogUWSocial, Log, TEXT("UWChatSubsystem initialized"));
}

void UUWChatSubsystem::Deinitialize()
{
	// Unsubscribe from chat messages
	if (ChatMessageHandle.IsValid())
	{
		if (UUWGameplayMessageSubsystem* MsgSys = UUWGameplayMessageSubsystem::Get(GetGameInstance()))
		{
			MsgSys->StopListening(ChatMessageHandle);
		}
	}

	JoinedChannels.Empty();
	ChannelHistory.Empty();
	ChannelConfigs.Empty();
	LastSendTimes.Empty();
	Super::Deinitialize();
}

// ========================================================================
// Channel Management
// ========================================================================

void UUWChatSubsystem::JoinChannel(EUWChatChannel Channel)
{
	if (JoinedChannels.Contains(Channel))
	{
		OnChatChannelJoined.Broadcast(Channel, true);
		return;
	}

	const FUWChatChannelConfig& Config = GetChannelConfig(Channel);
	if (!Config.bEnabled)
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Cannot join disabled chat channel %d"), static_cast<int32>(Channel));
		OnChatChannelJoined.Broadcast(Channel, false);
		return;
	}

	JoinedChannels.Add(Channel);

	if (!ChannelHistory.Contains(Channel))
	{
		ChannelHistory.Add(Channel, TArray<FUWChatMessage>());
	}

	UE_LOG(LogUWSocial, Log, TEXT("Joined chat channel %d"), static_cast<int32>(Channel));
	OnChatChannelJoined.Broadcast(Channel, true);
}

void UUWChatSubsystem::LeaveChannel(EUWChatChannel Channel)
{
	if (!JoinedChannels.Contains(Channel))
	{
		return;
	}

	JoinedChannels.Remove(Channel);
	UE_LOG(LogUWSocial, Log, TEXT("Left chat channel %d"), static_cast<int32>(Channel));
	OnChatChannelLeft.Broadcast(Channel);
}

bool UUWChatSubsystem::IsInChannel(EUWChatChannel Channel) const
{
	return JoinedChannels.Contains(Channel);
}

TArray<EUWChatChannel> UUWChatSubsystem::GetJoinedChannels() const
{
	return JoinedChannels.Array();
}

// ========================================================================
// Messaging
// ========================================================================

bool UUWChatSubsystem::SendMessage(EUWChatChannel Channel, const FString& Body)
{
	if (!JoinedChannels.Contains(Channel))
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Cannot send message to channel %d: not joined"), static_cast<int32>(Channel));
		return false;
	}

	if (Body.IsEmpty())
	{
		return false;
	}

	if (IsRateLimited(Channel))
	{
		UE_LOG(LogUWSocial, Warning, TEXT("Chat message rate limited on channel %d"), static_cast<int32>(Channel));
		return false;
	}

	const FUWChatChannelConfig& Config = GetChannelConfig(Channel);
	FString TruncatedBody = Body.Left(Config.MaxMessageLength);

	FUWChatMessage Message;
	Message.MessageID = GenerateMessageID();
	Message.Channel = Channel;
	Message.MessageType = EUWChatMessageType::Normal;
	Message.Body = TruncatedBody;
	Message.Timestamp = FDateTime::UtcNow();
	// SenderID and SenderDisplayName filled from local player
	if (const UWorld* World = GetGameInstance()->GetWorld())
	{
		if (const APlayerController* PC = World->GetFirstPlayerController())
		{
			if (const APlayerState* PS = PC->GetPlayerState<APlayerState>())
			{
				Message.SenderDisplayName = PS->GetPlayerName();
				Message.SenderID = FString::Printf(TEXT("%d"), PS->GetPlayerId());
			}
		}
	}

	// Broadcast via GameplayMessage system for cross-client replication
	if (UUWGameplayMessageSubsystem* MsgSys = UUWGameplayMessageSubsystem::Get(GetGameInstance()))
	{
		const FString ChannelStr = FString::Printf(TEXT("UW.Chat.%s"),
			*UEnum::GetValueAsString(Channel).RightChop(Channel == EUWChatChannel::Global ? 22 : 22));
		FGameplayTag MsgChannel = FGameplayTag::RequestGameplayTag(FName("UW.Chat"), false);

		FUWGameplayMessage GameMsg;
		GameMsg.Source = nullptr;
		GameMsg.Location = FVector::ZeroVector;
		GameMsg.Metadata.Add(FName("Body"), Message.Body);
		GameMsg.Metadata.Add(FName("SenderID"), Message.SenderID);
		GameMsg.Metadata.Add(FName("SenderName"), Message.SenderDisplayName);
		GameMsg.Metadata.Add(FName("MessageID"), Message.MessageID);
		GameMsg.IntValue = static_cast<int32>(Channel);

		if (MsgChannel.IsValid())
		{
			MsgSys->BroadcastMessage(MsgChannel, GameMsg);
		}
	}

	// Also add to local history immediately for responsive UI
	ReceiveMessage(Message);

	LastSendTimes.Add(Channel, FPlatformTime::Seconds());

	return true;
}

bool UUWChatSubsystem::SendWhisper(const FString& TargetPlayerID, const FString& Body)
{
	if (TargetPlayerID.IsEmpty() || Body.IsEmpty())
	{
		return false;
	}

	if (IsRateLimited(EUWChatChannel::Whisper))
	{
		return false;
	}

	FUWChatMessage Message;
	Message.MessageID = GenerateMessageID();
	Message.Channel = EUWChatChannel::Whisper;
	Message.MessageType = EUWChatMessageType::Normal;
	Message.Body = Body.Left(500);
	Message.TargetID = TargetPlayerID;
	Message.Timestamp = FDateTime::UtcNow();

	ReceiveMessage(Message);

	LastSendTimes.Add(EUWChatChannel::Whisper, FPlatformTime::Seconds());

	return true;
}

TArray<FUWChatMessage> UUWChatSubsystem::GetChannelHistory(EUWChatChannel Channel, int32 MaxMessages) const
{
	const TArray<FUWChatMessage>* History = ChannelHistory.Find(Channel);
	if (!History)
	{
		return TArray<FUWChatMessage>();
	}

	if (MaxMessages <= 0 || MaxMessages >= History->Num())
	{
		return *History;
	}

	// Return the most recent MaxMessages
	const int32 StartIndex = History->Num() - MaxMessages;
	TArray<FUWChatMessage> Result;
	Result.Reserve(MaxMessages);
	for (int32 i = StartIndex; i < History->Num(); ++i)
	{
		Result.Add((*History)[i]);
	}
	return Result;
}

void UUWChatSubsystem::ClearChannelHistory(EUWChatChannel Channel)
{
	if (TArray<FUWChatMessage>* History = ChannelHistory.Find(Channel))
	{
		History->Empty();
	}
}

// ========================================================================
// Configuration
// ========================================================================

FUWChatChannelConfig UUWChatSubsystem::GetChannelConfig(EUWChatChannel Channel) const
{
	const FUWChatChannelConfig* Config = ChannelConfigs.Find(Channel);
	if (Config)
	{
		return *Config;
	}

	FUWChatChannelConfig Default;
	Default.Channel = Channel;
	return Default;
}

void UUWChatSubsystem::SetChannelConfig(EUWChatChannel Channel, const FUWChatChannelConfig& Config)
{
	ChannelConfigs.Add(Channel, Config);
}

// ========================================================================
// Internal
// ========================================================================

void UUWChatSubsystem::ReceiveMessage(const FUWChatMessage& Message)
{
	TArray<FUWChatMessage>& History = ChannelHistory.FindOrAdd(Message.Channel);
	History.Add(Message);

	// Trim history if too long
	if (History.Num() > MaxHistoryPerChannel)
	{
		const int32 RemoveCount = History.Num() - MaxHistoryPerChannel;
		History.RemoveAt(0, RemoveCount);
	}

	OnChatMessageReceived.Broadcast(Message);
}

bool UUWChatSubsystem::IsRateLimited(EUWChatChannel Channel) const
{
	const double* LastTime = LastSendTimes.Find(Channel);
	if (!LastTime)
	{
		return false;
	}

	const FUWChatChannelConfig& Config = GetChannelConfig(Channel);
	const double Now = FPlatformTime::Seconds();
	return (Now - *LastTime) < Config.RateLimitSeconds;
}

void UUWChatSubsystem::InitializeDefaultConfigs()
{
	auto MakeConfig = [](EUWChatChannel Channel, const FText& Name, const FLinearColor& Color, float RateLimit) -> FUWChatChannelConfig
	{
		FUWChatChannelConfig Config;
		Config.Channel = Channel;
		Config.DisplayName = Name;
		Config.ChannelColor = Color;
		Config.RateLimitSeconds = RateLimit;
		Config.bEnabled = true;
		return Config;
	};

	ChannelConfigs.Add(EUWChatChannel::Global, MakeConfig(EUWChatChannel::Global, NSLOCTEXT("UWChat", "Global", "Global"), FLinearColor(1.0f, 1.0f, 1.0f), 1.0f));
	ChannelConfigs.Add(EUWChatChannel::World, MakeConfig(EUWChatChannel::World, NSLOCTEXT("UWChat", "World", "World"), FLinearColor(0.5f, 1.0f, 0.5f), 0.5f));
	ChannelConfigs.Add(EUWChatChannel::Group, MakeConfig(EUWChatChannel::Group, NSLOCTEXT("UWChat", "Group", "Group"), FLinearColor(0.5f, 0.5f, 1.0f), 0.3f));
	ChannelConfigs.Add(EUWChatChannel::Whisper, MakeConfig(EUWChatChannel::Whisper, NSLOCTEXT("UWChat", "Whisper", "Whisper"), FLinearColor(1.0f, 0.5f, 1.0f), 0.5f));
	ChannelConfigs.Add(EUWChatChannel::System, MakeConfig(EUWChatChannel::System, NSLOCTEXT("UWChat", "System", "System"), FLinearColor(1.0f, 1.0f, 0.0f), 0.0f));
	ChannelConfigs.Add(EUWChatChannel::Team, MakeConfig(EUWChatChannel::Team, NSLOCTEXT("UWChat", "Team", "Team"), FLinearColor(0.2f, 0.8f, 1.0f), 0.3f));
}

FString UUWChatSubsystem::GenerateMessageID() const
{
	return FGuid::NewGuid().ToString(EGuidFormats::Short);
}
