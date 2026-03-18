// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWPersonalityTypes.generated.h"

/**
 * FUWPersonalityProfile — 3→9→27 personality model.
 *
 * 3 Super-Axes: Temperament (feel), Agency (act), Sociality (relate)
 * 9 Spectra: continuous float 0.0–1.0, drive 95% of decisions
 * 27 Facets: per-spectrum offsets for granularity when needed
 *
 * Low (0.0) and High (1.0) poles for each spectrum:
 *   Stability:      volatile ↔ calm
 *   Optimism:       pessimistic ↔ hopeful
 *   Sensitivity:    thick-skinned ↔ hyper-empathetic
 *   Assertiveness:  passive ↔ dominant
 *   Discipline:     impulsive ↔ methodical
 *   RiskTolerance:  cautious ↔ reckless
 *   Warmth:         cold ↔ affectionate
 *   Trust:          suspicious ↔ naive
 *   Morality:       selfish ↔ altruistic
 */
USTRUCT(BlueprintType)
struct UWAI_API FUWPersonalityProfile
{
	GENERATED_BODY()

	// ===== Temperament =====

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality|Temperament",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Stability = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality|Temperament",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Optimism = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality|Temperament",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Sensitivity = 0.5f;

	// ===== Agency =====

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality|Agency",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Assertiveness = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality|Agency",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Discipline = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality|Agency",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float RiskTolerance = 0.5f;

	// ===== Sociality =====

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality|Sociality",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Warmth = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality|Sociality",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Trust = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality|Sociality",
		meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Morality = 0.5f;

	// ===== Facet Offsets =====

	/** Per-facet offsets (-0.3 to +0.3), added to parent spectrum base. Key = facet tag. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Personality", AdvancedDisplay)
	TMap<FGameplayTag, float> FacetOffsets;

	// ===== Accessors =====

	/** Get spectrum value by tag. Returns 0.5 if tag not recognized. */
	float GetSpectrum(const FGameplayTag& SpectrumTag) const;

	/** Get effective facet value = parent spectrum + offset, clamped 0–1. */
	float GetFacet(const FGameplayTag& FacetTag) const;
};

/** Maps a facet tag to its parent spectrum tag. Returns empty tag if not a valid facet. */
UWAI_API const FGameplayTag& GetParentSpectrumForFacet(const FGameplayTag& FacetTag);
