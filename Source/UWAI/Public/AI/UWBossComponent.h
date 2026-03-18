// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWBossComponent.generated.h"

class UUWBossPhaseConfig;
class UUWNPCCombatProfile;
class UGameplayAbility;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWBossPhaseChanged, int32, OldPhase, int32, NewPhase);

/**
 * UWBossComponent — HP-threshold phase transition state machine for boss NPCs.
 *
 * Overlays on the normal GOAP planner: each phase can swap available abilities,
 * disable RPAI action tags, override aggression, play transition montages,
 * and spawn reinforcement waves via the AI Director.
 *
 * Not a boss? Don't add this component. CombatProfile.IsBoss() checks for BossPhases.
 */
UCLASS(ClassGroup = (UW), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWBossComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWBossComponent();

	/** Initialize from CombatProfile's BossPhases array */
	void InitFromCombatProfile(const UUWNPCCombatProfile* Profile);

	/** Called when NPC health changes — checks for phase transition */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Boss")
	void OnHealthChanged(float NewHealthPercent);

	UFUNCTION(BlueprintPure, Category = "UW|AI|Boss")
	int32 GetCurrentPhase() const { return CurrentPhase; }

	UFUNCTION(BlueprintPure, Category = "UW|AI|Boss")
	const UUWBossPhaseConfig* GetCurrentPhaseConfig() const;

	/** Get abilities available in current phase */
	TArray<TSubclassOf<UGameplayAbility>> GetCurrentAbilities() const;

	/** Check if an RPAI action tag is disabled in current phase */
	bool IsActionDisabled(const FGameplayTag& ActionTag) const;

	/** Get aggression override for current phase (-1 = use profile default) */
	float GetCurrentAggressionOverride() const;

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Boss")
	FUWBossPhaseChanged OnPhaseChanged;

private:
	void TransitionToPhase(int32 NewPhaseIndex);

	UPROPERTY()
	TArray<TObjectPtr<UUWBossPhaseConfig>> PhaseConfigs;

	int32 CurrentPhase = 0;
	bool bTransitioning = false;
};
