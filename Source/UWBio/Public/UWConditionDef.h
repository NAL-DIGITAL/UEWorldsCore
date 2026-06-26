// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWConditionDef — RimWorld-Hediff-style persistent condition definition.
// See docs/architecture/universal-simulation-architecture.md section 6.5.
//
// FUWConditionStage is declared in UWSimulation/Public/UWSimulationTypes.h
// so simulation engines can reason about stages without depending on UWBio.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWSimulationTypes.h"
#include "UWConditionDef.generated.h"

UCLASS(BlueprintType)
class UWBIO_API UUWConditionDef : public UDataAsset
{
	GENERATED_BODY()

public:
	// ------- Identity -------

	/** Canonical tag identifying this condition (e.g., UW.Condition.Wound.Cut). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FGameplayTag ConditionTag;

	/** Optional body-part tag (e.g., UW.Body.ArmLeft) — empty for whole-body conditions. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FGameplayTag BodyPartTag;

	// ------- Severity -------

	/** Severity ceiling. Above this the condition is at full effect. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Severity")
	float MaxSeverity = 1.0f;

	/** Progression rate in severity units per game day (positive = worsens over time). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Severity")
	float SeverityPerDay = 0.0f;

	/** Natural healing rate in severity units per game day (positive = heals over time). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Severity")
	float SeverityHealPerDay = 0.0f;

	// ------- Physical -------

	/** Blood loss per game day at full severity (scaled by current severity / MaxSeverity). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical")
	float BleedRate = 0.0f;

	/** Per-day probability (0..1) of spawning an infection condition. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical")
	float InfectionChance = 0.0f;

	/** Pain contribution at full severity (added to UWNeedsAttributeSet::Pain). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Physical")
	float PainContribution = 0.0f;

	// ------- Stages -------

	/** Ordered stages by ascending MinSeverity — determines active effects/tags. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stages")
	TArray<FUWConditionStage> Stages;

	// ------- Contagion -------

	/** If true, this condition is routed through UWContagionSubsystem for spread. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contagion")
	bool bContagious = false;

	/** Payload tag handed to UWContagionSubsystem (e.g., UW.Contagion.Disease.Influenza). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Contagion")
	FGameplayTag ContagionPayloadTag;

	// ------- Tending -------

	/** If true, a doctor/medic action can reduce severity / pause progression. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tending")
	bool bTendable = false;

	/** Tended-effect duration in game hours (how long the tending lasts). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tending")
	float TendDurationHours = 0.0f;

	// ------- Helpers -------

	/**
	 * Get the index into Stages that matches the supplied severity.
	 * Returns INDEX_NONE (-1) if no stage qualifies (severity below first stage).
	 * Picks the highest-MinSeverity stage whose threshold has been crossed.
	 */
	UFUNCTION(BlueprintPure, Category = "Condition")
	int32 GetStageIndexForSeverity(float Severity) const;
};
