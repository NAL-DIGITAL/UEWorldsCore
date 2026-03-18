// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Abilities/GameplayAbility.h"
#include "UWNPCTypes.h"
#include "UWNPCCombatProfile.generated.h"

class UUWBossPhaseConfig;
class UUWAffordanceRuleSet;

/**
 * UWNPCCombatProfile — defines how an NPC fights.
 *
 * CombatProfile doesn't dictate specific RPAI actions — it modulates scoring.
 * Same GOAP planner + same action tasks, but a Guard, Sniper, and Flanker
 * behave completely differently because of these weights.
 */
UCLASS(BlueprintType)
class UWAI_API UUWNPCCombatProfile : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Preferred engagement distance (melee=200, ranged=2000, sniper=5000) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0"))
	float PreferredRange = 200.0f;

	/** How aggressive the NPC is (0=cautious, 1=reckless). Modulates action scoring. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AggressionLevel = 0.5f;

	/** GAS abilities this NPC can use in combat */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TArray<TSubclassOf<UGameplayAbility>> AvailableAbilities;

	/** How willing the NPC is to use cover */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	EUWCoverUsage CoverUsage = EUWCoverUsage::Never;

	/** Tendency to seek flanking positions (0=never, 1=always tries) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FlankingTendency = 0.0f;

	/** Boss phase configs. Empty = not a boss. Ordered by PhaseIndex. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boss")
	TArray<TObjectPtr<UUWBossPhaseConfig>> BossPhases;

	/** Affordance rules for environment object interaction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment")
	TObjectPtr<UUWAffordanceRuleSet> AffordanceRuleSet = nullptr;

	/** How far the NPC scans for usable environment objects */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Environment", meta = (ClampMin = "0.0"))
	float EnvironmentScanRadius = 800.0f;

	// ─── Computed helpers ──────────────────────────────────────────────

	bool IsBoss() const { return BossPhases.Num() > 0; }

	/** Max range constant for scoring normalization (sniper max = 5000) */
	static constexpr float MaxRange = 5000.0f;

	/** Score multiplier for melee actions (higher for melee NPCs) */
	float GetRangeScoreMelee() const { return 1.0f - FMath::Clamp(PreferredRange / MaxRange, 0.0f, 1.0f); }

	/** Score multiplier for ranged actions (higher for ranged NPCs) */
	float GetRangeScoreRanged() const { return FMath::Clamp(PreferredRange / MaxRange, 0.0f, 1.0f); }

	/** Cover weight for RPAI scoring: Never=0, Opportunistic=0.5, Preferred=1.0 */
	float GetCoverWeight() const
	{
		switch (CoverUsage)
		{
		case EUWCoverUsage::Never:         return 0.0f;
		case EUWCoverUsage::Opportunistic: return 0.5f;
		case EUWCoverUsage::Preferred:     return 1.0f;
		default:                           return 0.0f;
		}
	}
};
