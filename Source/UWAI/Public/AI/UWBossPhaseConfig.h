// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Abilities/GameplayAbility.h"
#include "UWBossPhaseConfig.generated.h"

class UUWSpawnWaveConfig;

/**
 * UWBossPhaseConfig — defines a single boss phase.
 * Boss phases are ordered by PhaseIndex in CombatProfile.BossPhases.
 * Transition occurs when NPC HP falls at or below HealthThreshold.
 */
UCLASS(BlueprintType)
class UWAI_API UUWBossPhaseConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Phase number (0-based). Phases must be ordered by HealthThreshold descending. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
	int32 PhaseIndex = 0;

	/** HP ratio threshold to enter this phase (0.7 = phase starts at 70% HP remaining) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HealthThreshold = 1.0f;

	/** Abilities available in this phase (replaces previous phase abilities) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
	TArray<TSubclassOf<UGameplayAbility>> AvailableAbilities;

	/** RPAI action tags disabled in this phase */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
	FGameplayTagContainer DisabledActions;

	/** Optional wave to spawn when entering this phase */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
	TObjectPtr<UUWSpawnWaveConfig> SpawnWave = nullptr;

	/** -1 = use CombatProfile default, 0-1 = override aggression for this phase */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
	float AggressionOverride = -1.0f;

	/** Optional tag for special phase behavior (e.g., UW.Boss.Behavior.Enrage) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
	FGameplayTag SpecialBehaviorTag;

	/** Animation to play during phase transition */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Phase")
	TObjectPtr<UAnimMontage> TransitionMontage = nullptr;
};
