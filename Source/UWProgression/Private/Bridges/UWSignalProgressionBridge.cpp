// Copyright NALWorlds Team. All Rights Reserved.

#include "Bridges/UWSignalProgressionBridge.h"
#include "Quest/UWQuestComponent.h"
#include "Progression/UWAchievementSubsystem.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

void UUWSignalProgressionBridge::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Default channels if none configured
	if (ListenChannels.IsEmpty())
	{
		ListenChannels.AddTag(FGameplayTag::RequestGameplayTag(FName("UW.Signal"), false));
	}

	// Subscribe to all configured channels
	UUWGameplayMessageSubsystem* MsgSys = UUWGameplayMessageSubsystem::Get(this);
	if (!MsgSys)
	{
		return;
	}

	for (const FGameplayTag& Channel : ListenChannels)
	{
		if (Channel.IsValid())
		{
			FUWMessageListenerHandle Handle = MsgSys->ListenForMessage(Channel,
				[this](FGameplayTag InChannel, const FUWGameplayMessage& Msg)
				{
					OnMessage(InChannel, Msg);
				});
			ListenerHandles.Add(Handle);
		}
	}
}

void UUWSignalProgressionBridge::Deinitialize()
{
	if (UUWGameplayMessageSubsystem* MsgSys = UUWGameplayMessageSubsystem::Get(this))
	{
		for (FUWMessageListenerHandle& Handle : ListenerHandles)
		{
			MsgSys->StopListening(Handle);
		}
	}
	ListenerHandles.Empty();

	Super::Deinitialize();
}

void UUWSignalProgressionBridge::OnMessage(FGameplayTag Channel, const FUWGameplayMessage& Message)
{
	RouteToQuests(Channel, Message);
	RouteToAchievements(Channel, Message);
}

void UUWSignalProgressionBridge::RouteToQuests(FGameplayTag Channel, const FUWGameplayMessage& Message)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Route signal events to quest components on all player pawns.
	// The quest component filters by its own objective requirements.
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				if (UUWQuestComponent* QuestComp = Pawn->FindComponentByClass<UUWQuestComponent>())
				{
					// Report as a generic interaction — quests that track this
					// signal tag will advance their matching objectives.
					// The Channel tag acts as the objective trigger tag.
					QuestComp->ReportObjectiveProgress(nullptr, Channel.GetTagName(),
						FMath::Max(1, Message.IntValue));
				}
			}
		}
	}
}

void UUWSignalProgressionBridge::RouteToAchievements(FGameplayTag Channel, const FUWGameplayMessage& Message)
{
	if (UUWAchievementSubsystem* Achievements = GetWorld()->GetSubsystem<UUWAchievementSubsystem>())
	{
		// Forward the signal channel tag as an achievement trigger.
		// Achievements that have this trigger tag registered will advance.
		Achievements->ReportProgress(Channel, FMath::Max(1, Message.IntValue));
	}
}
