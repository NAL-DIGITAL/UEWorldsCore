// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWMutator.generated.h"

class AUWGameModeBase;
class AUWCharacter;

/**
 * UUWMutator — composable game rule modifier.
 * Applied on top of any game mode to modify rules (gravity, damage, speed, etc.)
 * without subclassing. Multiple mutators compose via the MutatorSubsystem.
 */
UCLASS(Abstract, Blueprintable, EditInlineNew, DefaultToInstanced)
class UWGAMEPLAY_API UUWMutator : public UObject
{
	GENERATED_BODY()

public:
	/** Tag identifying this mutator type */
	UPROPERTY(EditDefaultsOnly, Category = "Mutator")
	FGameplayTag MutatorTag;

	/** Display name for UI */
	UPROPERTY(EditDefaultsOnly, Category = "Mutator")
	FText DisplayName;

	/** Description for UI */
	UPROPERTY(EditDefaultsOnly, Category = "Mutator")
	FText Description;

	/** Tags of mutators this one is incompatible with */
	UPROPERTY(EditDefaultsOnly, Category = "Mutator")
	FGameplayTagContainer IncompatibleWith;

	/** Called when mutator is activated on a game mode */
	virtual void OnActivated(AUWGameModeBase* GameMode) {}

	/** Called when mutator is deactivated */
	virtual void OnDeactivated(AUWGameModeBase* GameMode) {}

	/** Called when a player spawns (apply per-player effects) */
	virtual void OnPlayerSpawned(AUWCharacter* Character) {}

	/** Modify outgoing damage (called from damage pipeline) */
	virtual void ModifyDamage(float& Damage, const FGameplayTagContainer& DamageTags) {}

	/** Check if compatible with another mutator */
	bool IsCompatibleWith(const UUWMutator* Other) const;
};
