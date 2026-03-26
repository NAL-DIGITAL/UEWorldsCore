// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

struct FUWDamageContext;

/**
 * Global static delegates for decoupled cross-module communication.
 *
 * Modules that need to communicate across dependency boundaries broadcast
 * through these delegates rather than including each other's headers.
 * This breaks circular module dependencies (e.g. UWCharacter ↔ UWGameplay).
 */
struct UEWORLDSCORE_API FUWCoreDelegates
{
	// === Damage & Feedback ===

	/**
	 * Fired when a character takes damage and wants game-juice feedback
	 * (screen shake, hit-stop, camera kick, etc.)
	 * Publisher:  AUWCharacter (UWCharacter module)
	 * Subscriber: UUWFeedbackSubsystem (UWGameplay module)
	 */
	DECLARE_MULTICAST_DELEGATE_FourParams(FOnGameFeedbackRequested,
		FGameplayTag /*EventTag*/, AActor* /*Instigator*/, AActor* /*Target*/, FVector /*Location*/);
	static FOnGameFeedbackRequested OnGameFeedbackRequested;

	/**
	 * Fired when an actor receives damage and needs visual feedback
	 * (floating damage numbers, hit direction indicator).
	 * Publisher:  AUWCharacter (UWCharacter module)
	 * Subscriber: UUWDamageFeedbackComponent (UWCombat module)
	 */
	DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnDamageVisualRequested,
		AActor* /*Target*/, float /*FinalDamage*/, const FUWDamageContext& /*Context*/);
	static FOnDamageVisualRequested OnDamageVisualRequested;
};
