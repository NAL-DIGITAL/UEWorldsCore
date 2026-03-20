// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWMutatorSubsystem.generated.h"

class UUWMutator;
class AUWGameModeBase;
class AUWCharacter;

/**
 * Manages active mutators for the current game instance.
 * Handles activation/deactivation, compatibility checks, and lifecycle hooks.
 */
UCLASS()
class UWGAMEPLAY_API UUWMutatorSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Activate a mutator by class. Returns false if incompatible with existing mutators. */
	UFUNCTION(BlueprintCallable, Category = "UW Mutators")
	bool ActivateMutator(TSubclassOf<UUWMutator> MutatorClass, AUWGameModeBase* GameMode);

	/** Deactivate a mutator by tag. */
	UFUNCTION(BlueprintCallable, Category = "UW Mutators")
	bool DeactivateMutator(FGameplayTag MutatorTag, AUWGameModeBase* GameMode);

	/** Deactivate all mutators. */
	UFUNCTION(BlueprintCallable, Category = "UW Mutators")
	void DeactivateAll(AUWGameModeBase* GameMode);

	/** Check if a mutator is active. */
	UFUNCTION(BlueprintPure, Category = "UW Mutators")
	bool IsMutatorActive(FGameplayTag MutatorTag) const;

	/** Get all active mutator tags. */
	UFUNCTION(BlueprintPure, Category = "UW Mutators")
	FGameplayTagContainer GetActiveMutatorTags() const;

	/** Called when a player spawns — applies all active mutator effects. */
	void NotifyPlayerSpawned(AUWCharacter* Character);

	/** Called from damage pipeline — lets mutators modify damage. */
	void ModifyDamage(float& Damage, const FGameplayTagContainer& DamageTags);

	/** Get active mutator instances (for inspection). */
	const TArray<TObjectPtr<UUWMutator>>& GetActiveMutators() const { return ActiveMutators; }

private:
	UPROPERTY()
	TArray<TObjectPtr<UUWMutator>> ActiveMutators;

	/** Check if a new mutator would conflict with any active mutator. */
	bool HasConflict(const UUWMutator* NewMutator) const;
};
