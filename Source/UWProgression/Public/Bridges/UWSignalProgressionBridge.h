// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWSignalProgressionBridge.generated.h"

class UUWQuestComponent;
class UUWAchievementSubsystem;
class UUWEconomySubsystem;

/**
 * UUWSignalProgressionBridge — bridges the Signal/Message system to
 * Progression (quests, achievements, economy).
 *
 * Listens for GameplayMessages on configurable channels and translates
 * them into quest progress reports, achievement trigger events, and
 * optional currency grants.  This decouples UWObjects (signal senders)
 * from UWProgression (progress consumers) while enabling creators to
 * wire full game loops: Switch → Door → QuestProgress.
 *
 * Common message channels:
 *   UW.Signal.Activated      — a primitive was activated
 *   UW.Signal.Deactivated    — a primitive was deactivated
 *   UW.Signal.Collected      — a pickup was collected
 *   UW.Signal.Killed         — an AI was killed
 *   UW.Signal.ZoneEntered    — a player entered a zone
 *   UW.Signal.Completed      — a sequence/puzzle was completed
 */
UCLASS()
class UWPROGRESSION_API UUWSignalProgressionBridge : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	/** Channels this bridge listens to. Hierarchical matching:
	 *  subscribing to UW.Signal matches UW.Signal.Activated, etc. */
	UPROPERTY(EditAnywhere, Category = "UW|Progression|Bridge")
	FGameplayTagContainer ListenChannels;

private:
	/** Handle incoming gameplay messages and route to progression systems. */
	void OnMessage(FGameplayTag Channel, const FUWGameplayMessage& Message);

	/** Route to quest components on the message target (or all players). */
	void RouteToQuests(FGameplayTag Channel, const FUWGameplayMessage& Message);

	/** Route to achievement subsystem. */
	void RouteToAchievements(FGameplayTag Channel, const FUWGameplayMessage& Message);

	TArray<FUWMessageListenerHandle> ListenerHandles;
};
