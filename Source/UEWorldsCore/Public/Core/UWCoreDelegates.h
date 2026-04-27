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

	// === Economy ===

	/**
	 * Fired when a script wants to give currency to a player.
	 * Publisher:  UUWScriptingSubsystem (UEWorldsCore module)
	 * Subscriber: UUWEconomySubsystem (UWProgression module)
	 * Returns true via out-param if the currency was successfully granted.
	 */
	DECLARE_DELEGATE_RetVal_TwoParams(bool, FOnGivePlayerCurrency,
		FName /*CurrencyID*/, int64 /*Amount*/);
	static FOnGivePlayerCurrency OnGivePlayerCurrency;

	// === Networking / Shared Authority ===

	/**
	 * Fired when a game mode requests that the shared-authority subsystem
	 * (UWConnect/UWSharedAuthoritySubsystem) activate for the current match.
	 * Publisher:  AUWGameModeBase (UWGameplay module)
	 * Subscriber: UWConnect (TODO — wire UUWSharedAuthoritySubsystem to subscribe)
	 *
	 * The payload is a non-owning pointer to the resolved subsystem (or nullptr
	 * when the lookup failed); subscribers are expected to handle null gracefully.
	 */
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnSharedModeRequested, UObject* /*SharedAuthSubsystem*/);
	static FOnSharedModeRequested OnSharedModeRequested;

	// === Undo/Redo ===

	/**
	 * Fired when a script requests undo.
	 * Publisher:  UUWScriptingSubsystem (UEWorldsCore module)
	 * Subscriber: UUWCreatorSubsystem (UWCreator module)
	 * Returns true if undo was successful.
	 */
	DECLARE_DELEGATE_RetVal(bool, FOnUndoRequested);
	static FOnUndoRequested OnUndoRequested;

	/**
	 * Fired when a script requests redo.
	 * Publisher:  UUWScriptingSubsystem (UEWorldsCore module)
	 * Subscriber: UUWCreatorSubsystem (UWCreator module)
	 * Returns true if redo was successful.
	 */
	DECLARE_DELEGATE_RetVal(bool, FOnRedoRequested);
	static FOnRedoRequested OnRedoRequested;
};
