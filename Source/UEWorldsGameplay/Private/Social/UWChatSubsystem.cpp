// Copyright NALWorlds Team. All Rights Reserved.

#include "Social/UWChatSubsystem.h"
#include "Social/UWSocialSubsystem.h"
#include "Kismet/GameplayStatics.h"

void UUWChatSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Initialize channel histories
	ChannelHistory.Add(EUWChatChannel::Local, FUWChatMessageArray());
	ChannelHistory.Add(EUWChatChannel::World, FUWChatMessageArray());
	ChannelHistory.Add(EUWChatChannel::Party, FUWChatMessageArray());
	ChannelHistory.Add(EUWChatChannel::Team, FUWChatMessageArray());
	ChannelHistory.Add(EUWChatChannel::System, FUWChatMessageArray());
	ChannelHistory.Add(EUWChatChannel::Announce, FUWChatMessageArray());

	InitializeQuickChat();
}

void UUWChatSubsystem::Deinitialize()
{
	Super::Deinitialize();
}

bool UUWChatSubsystem::SendLocalMessage(const FString& Content, FVector Location)
{
	if (!ChatSettings.bEnableLocalChat || Content.IsEmpty())
	{
		return false;
	}

	FUWChatMessage Message = CreateMessage(EUWChatChannel::Local, Content);
	Message.SenderLocation = Location;

	AddMessageToHistory(Message);

	// TODO: Send to server for distribution to nearby players
	return true;
}

bool UUWChatSubsystem::SendWorldMessage(const FString& Content)
{
	if (!ChatSettings.bEnableWorldChat || Content.IsEmpty())
	{
		return false;
	}

	FUWChatMessage Message = CreateMessage(EUWChatChannel::World, Content);
	AddMessageToHistory(Message);

	// TODO: Send to server
	return true;
}

bool UUWChatSubsystem::SendPartyMessage(const FString& Content)
{
	if (Content.IsEmpty())
	{
		return false;
	}

	// Check if in party
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (!SocialSubsystem->IsInParty())
		{
			return false;
		}
	}

	FUWChatMessage Message = CreateMessage(EUWChatChannel::Party, Content);
	AddMessageToHistory(Message);

	// TODO: Send to server
	return true;
}

bool UUWChatSubsystem::SendTeamMessage(const FString& Content)
{
	if (Content.IsEmpty())
	{
		return false;
	}

	FUWChatMessage Message = CreateMessage(EUWChatChannel::Team, Content);
	AddMessageToHistory(Message);

	// TODO: Send to server
	return true;
}

bool UUWChatSubsystem::SendWhisper(const FString& ReceiverID, const FString& Content)
{
	if (!ChatSettings.bEnableWhispers || Content.IsEmpty() || ReceiverID.IsEmpty())
	{
		return false;
	}

	// Check if blocked
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (SocialSubsystem->IsPlayerBlocked(ReceiverID))
		{
			return false;
		}
	}

	FUWChatMessage Message = CreateMessage(EUWChatChannel::Whisper, Content);
	Message.ReceiverID = ReceiverID;

	// Add to conversation
	if (!Conversations.Contains(ReceiverID))
	{
		FUWChatConversation NewConvo;
		NewConvo.ConversationID = ReceiverID;
		Conversations.Add(ReceiverID, NewConvo);
	}

	Conversations[ReceiverID].Messages.Add(Message);
	Conversations[ReceiverID].LastActivity = FDateTime::Now();

	OnConversationUpdated.Broadcast(ReceiverID, Conversations[ReceiverID]);

	// TODO: Send to server
	return true;
}

bool UUWChatSubsystem::SendEmoteAction(const FString& Action, EUWChatChannel Channel)
{
	if (Action.IsEmpty())
	{
		return false;
	}

	FUWChatMessage Message = CreateMessage(Channel, Action, EUWMessageType::Emote);
	AddMessageToHistory(Message);

	// TODO: Send to server
	return true;
}

bool UUWChatSubsystem::SendQuickChat(FName PhraseID, EUWChatChannel Channel)
{
	const FUWQuickChatPhrase* Phrase = QuickChatPhrases.FindByPredicate([&PhraseID](const FUWQuickChatPhrase& P) {
		return P.PhraseID == PhraseID;
	});

	if (!Phrase)
	{
		return false;
	}

	return SendLocalMessage(Phrase->DisplayText.ToString(), FVector::ZeroVector);
}

TArray<FUWChatMessage> UUWChatSubsystem::GetRecentMessages(EUWChatChannel Channel, int32 Count) const
{
	if (const FUWChatMessageArray* HistoryWrapper = ChannelHistory.Find(Channel))
	{
		const TArray<FUWChatMessage>& History = HistoryWrapper->Messages;
		int32 StartIndex = FMath::Max(0, History.Num() - Count);
		TArray<FUWChatMessage> RecentMessages;

		for (int32 i = StartIndex; i < History.Num(); i++)
		{
			RecentMessages.Add(History[i]);
		}

		return RecentMessages;
	}

	return TArray<FUWChatMessage>();
}

FUWChatConversation UUWChatSubsystem::GetConversation(const FString& PlayerID) const
{
	if (const FUWChatConversation* Convo = Conversations.Find(PlayerID))
	{
		return *Convo;
	}

	return FUWChatConversation();
}

TArray<FUWChatConversation> UUWChatSubsystem::GetAllConversations() const
{
	TArray<FUWChatConversation> AllConvos;
	Conversations.GenerateValueArray(AllConvos);

	// Sort by last activity
	AllConvos.Sort([](const FUWChatConversation& A, const FUWChatConversation& B) {
		return A.LastActivity > B.LastActivity;
	});

	return AllConvos;
}

int32 UUWChatSubsystem::GetTotalUnreadCount() const
{
	int32 Total = 0;

	// Channel unreads
	for (const auto& Pair : ChannelUnreadCounts)
	{
		Total += Pair.Value;
	}

	// Conversation unreads
	for (const auto& Pair : Conversations)
	{
		Total += Pair.Value.UnreadCount;
	}

	return Total;
}

void UUWChatSubsystem::MarkConversationRead(const FString& ConversationID)
{
	if (FUWChatConversation* Convo = Conversations.Find(ConversationID))
	{
		Convo->UnreadCount = 0;
		UpdateUnreadCount();
	}
}

void UUWChatSubsystem::MarkChannelRead(EUWChatChannel Channel)
{
	if (ChannelUnreadCounts.Contains(Channel))
	{
		ChannelUnreadCounts[Channel] = 0;
		UpdateUnreadCount();
	}
}

void UUWChatSubsystem::SetChatSettings(const FUWChatSettings& Settings)
{
	ChatSettings = Settings;
	// TODO: Save to profile
}

void UUWChatSubsystem::MutePlayer(const FString& PlayerID)
{
	MutedPlayers.Add(PlayerID);
}

void UUWChatSubsystem::UnmutePlayer(const FString& PlayerID)
{
	MutedPlayers.Remove(PlayerID);
}

bool UUWChatSubsystem::IsPlayerMuted(const FString& PlayerID) const
{
	return MutedPlayers.Contains(PlayerID);
}

void UUWChatSubsystem::MuteChannel(EUWChatChannel Channel)
{
	MutedChannels.Add(Channel);
}

void UUWChatSubsystem::UnmuteChannel(EUWChatChannel Channel)
{
	MutedChannels.Remove(Channel);
}

bool UUWChatSubsystem::IsChannelMuted(EUWChatChannel Channel) const
{
	return MutedChannels.Contains(Channel);
}

TArray<FUWQuickChatPhrase> UUWChatSubsystem::GetQuickChatByCategory(FName Category) const
{
	TArray<FUWQuickChatPhrase> Result;

	for (const FUWQuickChatPhrase& Phrase : QuickChatPhrases)
	{
		if (Phrase.Category == Category)
		{
			Result.Add(Phrase);
		}
	}

	return Result;
}

bool UUWChatSubsystem::ReportMessage(const FString& MessageID, const FString& Reason)
{
	// TODO: Send report to server
	return true;
}

void UUWChatSubsystem::HandleIncomingMessage(const FUWChatMessage& Message)
{
	if (!ShouldShowMessage(Message))
	{
		return;
	}

	FUWChatMessage ProcessedMessage = Message;

	// Apply profanity filter if enabled
	if (ChatSettings.bProfanityFilter)
	{
		ProcessedMessage.Content = FilterProfanity(ProcessedMessage.Content);
	}

	if (Message.Channel == EUWChatChannel::Whisper)
	{
		// Add to conversation
		FString OtherPlayerID = Message.bIsLocalPlayer ? Message.ReceiverID : Message.SenderID;

		if (!Conversations.Contains(OtherPlayerID))
		{
			FUWChatConversation NewConvo;
			NewConvo.ConversationID = OtherPlayerID;
			Conversations.Add(OtherPlayerID, NewConvo);
		}

		Conversations[OtherPlayerID].Messages.Add(ProcessedMessage);
		Conversations[OtherPlayerID].LastActivity = FDateTime::Now();

		if (!Message.bIsLocalPlayer)
		{
			Conversations[OtherPlayerID].UnreadCount++;
		}

		OnConversationUpdated.Broadcast(OtherPlayerID, Conversations[OtherPlayerID]);
	}
	else
	{
		AddMessageToHistory(ProcessedMessage);

		if (!Message.bIsLocalPlayer && !IsChannelMuted(Message.Channel))
		{
			if (!ChannelUnreadCounts.Contains(Message.Channel))
			{
				ChannelUnreadCounts.Add(Message.Channel, 0);
			}
			ChannelUnreadCounts[Message.Channel]++;
		}
	}

	OnChatMessageReceived.Broadcast(ProcessedMessage);
	UpdateUnreadCount();
}

FUWChatMessage UUWChatSubsystem::CreateMessage(EUWChatChannel Channel, const FString& Content, EUWMessageType Type)
{
	FUWChatMessage Message;
	Message.MessageID = FGuid::NewGuid().ToString();
	Message.Channel = Channel;
	Message.MessageType = Type;
	Message.Timestamp = FDateTime::Now();
	Message.bIsLocalPlayer = true;

	// Get sender info from social subsystem
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		FUWPlayerProfile Profile = SocialSubsystem->GetLocalProfile();
		Message.SenderID = Profile.PlayerID;
		Message.SenderName = Profile.DisplayName;
	}

	// Apply profanity filter if enabled
	if (ChatSettings.bProfanityFilter)
	{
		Message.Content = FilterProfanity(Content);
	}
	else
	{
		Message.Content = Content;
	}

	return Message;
}

void UUWChatSubsystem::AddMessageToHistory(const FUWChatMessage& Message)
{
	if (!ChannelHistory.Contains(Message.Channel))
	{
		ChannelHistory.Add(Message.Channel, FUWChatMessageArray());
	}

	TArray<FUWChatMessage>& History = ChannelHistory[Message.Channel].Messages;
	History.Add(Message);

	// Trim history if too large
	while (History.Num() > ChatSettings.MaxHistorySize)
	{
		History.RemoveAt(0);
	}
}

FString UUWChatSubsystem::FilterProfanity(const FString& Content) const
{
	// Basic profanity filter - replace bad words with asterisks
	// TODO: Load word list from config/data asset
	static TArray<FString> BadWords = {
		TEXT("fuck"), TEXT("shit"), TEXT("ass"), TEXT("bitch"),
		TEXT("damn"), TEXT("crap"), TEXT("dick"), TEXT("pussy")
	};

	FString Filtered = Content;

	for (const FString& BadWord : BadWords)
	{
		FString Replacement;
		for (int32 i = 0; i < BadWord.Len(); i++)
		{
			Replacement += TEXT("*");
		}

		Filtered = Filtered.Replace(*BadWord, *Replacement, ESearchCase::IgnoreCase);
	}

	return Filtered;
}

bool UUWChatSubsystem::ShouldShowMessage(const FUWChatMessage& Message) const
{
	// Check if sender is muted
	if (IsPlayerMuted(Message.SenderID))
	{
		return false;
	}

	// Check if channel is muted
	if (IsChannelMuted(Message.Channel))
	{
		return false;
	}

	// Check if sender is blocked
	if (UUWSocialSubsystem* SocialSubsystem = GetGameInstance()->GetSubsystem<UUWSocialSubsystem>())
	{
		if (SocialSubsystem->IsPlayerBlocked(Message.SenderID))
		{
			return false;
		}
	}

	// Check channel settings
	switch (Message.Channel)
	{
	case EUWChatChannel::Local:
		return ChatSettings.bEnableLocalChat;

	case EUWChatChannel::World:
		return ChatSettings.bEnableWorldChat;

	case EUWChatChannel::Whisper:
		return ChatSettings.bEnableWhispers;

	default:
		return true;
	}
}

void UUWChatSubsystem::UpdateUnreadCount()
{
	OnUnreadCountChanged.Broadcast(GetTotalUnreadCount());
}

void UUWChatSubsystem::InitializeQuickChat()
{
	// Greetings
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("hello");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Hello", "Hello!");
		Phrase.Category = FName("Greetings");
		QuickChatPhrases.Add(Phrase);
	}
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("bye");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Bye", "Goodbye!");
		Phrase.Category = FName("Greetings");
		QuickChatPhrases.Add(Phrase);
	}
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("thanks");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Thanks", "Thanks!");
		Phrase.Category = FName("Greetings");
		QuickChatPhrases.Add(Phrase);
	}

	// Responses
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("yes");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Yes", "Yes");
		Phrase.Category = FName("Responses");
		QuickChatPhrases.Add(Phrase);
	}
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("no");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "No", "No");
		Phrase.Category = FName("Responses");
		QuickChatPhrases.Add(Phrase);
	}
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("okay");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Okay", "Okay");
		Phrase.Category = FName("Responses");
		QuickChatPhrases.Add(Phrase);
	}

	// Team
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("follow_me");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "FollowMe", "Follow me!");
		Phrase.Category = FName("Team");
		QuickChatPhrases.Add(Phrase);
	}
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("help");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Help", "Help!");
		Phrase.Category = FName("Team");
		QuickChatPhrases.Add(Phrase);
	}
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("wait");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Wait", "Wait!");
		Phrase.Category = FName("Team");
		QuickChatPhrases.Add(Phrase);
	}
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("go");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Go", "Go go go!");
		Phrase.Category = FName("Team");
		QuickChatPhrases.Add(Phrase);
	}

	// Fun
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("gg");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "GG", "GG!");
		Phrase.Category = FName("Fun");
		QuickChatPhrases.Add(Phrase);
	}
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("nice");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Nice", "Nice!");
		Phrase.Category = FName("Fun");
		QuickChatPhrases.Add(Phrase);
	}
	{
		FUWQuickChatPhrase Phrase;
		Phrase.PhraseID = FName("wow");
		Phrase.DisplayText = NSLOCTEXT("QuickChat", "Wow", "Wow!");
		Phrase.Category = FName("Fun");
		QuickChatPhrases.Add(Phrase);
	}
}
