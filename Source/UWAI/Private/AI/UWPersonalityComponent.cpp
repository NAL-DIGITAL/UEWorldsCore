// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWPersonalityComponent.h"
#include "AI/UWAITags.h"
#include "UWAI.h"

// ============================================================================
// Facet → Parent Spectrum mapping
// ============================================================================

namespace
{
	struct FFacetMapping
	{
		const FNativeGameplayTag* FacetTag;
		const FNativeGameplayTag* SpectrumTag;
	};

	// Initialized on first use via GetParentSpectrumForFacet
	TMap<FGameplayTag, FGameplayTag> GFacetToSpectrumMap;
	bool bFacetMapInitialized = false;

	void EnsureFacetMapInitialized()
	{
		if (bFacetMapInitialized) return;

		// Stability facets
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Composure, UWTags::AI_Spectrum_Stability);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Resilience, UWTags::AI_Spectrum_Stability);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Patience, UWTags::AI_Spectrum_Stability);

		// Optimism facets
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Hopefulness, UWTags::AI_Spectrum_Optimism);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Humor, UWTags::AI_Spectrum_Optimism);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Gratitude, UWTags::AI_Spectrum_Optimism);

		// Sensitivity facets
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Empathy, UWTags::AI_Spectrum_Sensitivity);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Aesthetic, UWTags::AI_Spectrum_Sensitivity);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_PainThreshold, UWTags::AI_Spectrum_Sensitivity);

		// Assertiveness facets
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Dominance, UWTags::AI_Spectrum_Assertiveness);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Initiative, UWTags::AI_Spectrum_Assertiveness);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Persuasion, UWTags::AI_Spectrum_Assertiveness);

		// Discipline facets
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Planning, UWTags::AI_Spectrum_Discipline);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Persistence, UWTags::AI_Spectrum_Discipline);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Orderliness, UWTags::AI_Spectrum_Discipline);

		// RiskTolerance facets
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Adventurousness, UWTags::AI_Spectrum_RiskTolerance);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Gambling, UWTags::AI_Spectrum_RiskTolerance);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Innovation, UWTags::AI_Spectrum_RiskTolerance);

		// Warmth facets
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Affection, UWTags::AI_Spectrum_Warmth);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Generosity, UWTags::AI_Spectrum_Warmth);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Forgiveness, UWTags::AI_Spectrum_Warmth);

		// Trust facets
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Openness, UWTags::AI_Spectrum_Trust);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Loyalty, UWTags::AI_Spectrum_Trust);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Vulnerability, UWTags::AI_Spectrum_Trust);

		// Morality facets
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Justice, UWTags::AI_Spectrum_Morality);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Honesty, UWTags::AI_Spectrum_Morality);
		GFacetToSpectrumMap.Add(UWTags::AI_Facet_Compassion, UWTags::AI_Spectrum_Morality);

		bFacetMapInitialized = true;
	}
}

const FGameplayTag& GetParentSpectrumForFacet(const FGameplayTag& FacetTag)
{
	EnsureFacetMapInitialized();
	if (const FGameplayTag* Found = GFacetToSpectrumMap.Find(FacetTag))
	{
		return *Found;
	}
	static FGameplayTag EmptyTag;
	return EmptyTag;
}

// ============================================================================
// FUWPersonalityProfile
// ============================================================================

float FUWPersonalityProfile::GetSpectrum(const FGameplayTag& SpectrumTag) const
{
	if (SpectrumTag == UWTags::AI_Spectrum_Stability)      return Stability;
	if (SpectrumTag == UWTags::AI_Spectrum_Optimism)       return Optimism;
	if (SpectrumTag == UWTags::AI_Spectrum_Sensitivity)    return Sensitivity;
	if (SpectrumTag == UWTags::AI_Spectrum_Assertiveness)  return Assertiveness;
	if (SpectrumTag == UWTags::AI_Spectrum_Discipline)     return Discipline;
	if (SpectrumTag == UWTags::AI_Spectrum_RiskTolerance)  return RiskTolerance;
	if (SpectrumTag == UWTags::AI_Spectrum_Warmth)         return Warmth;
	if (SpectrumTag == UWTags::AI_Spectrum_Trust)          return Trust;
	if (SpectrumTag == UWTags::AI_Spectrum_Morality)       return Morality;
	return 0.5f;
}

float FUWPersonalityProfile::GetFacet(const FGameplayTag& FacetTag) const
{
	const FGameplayTag& ParentSpectrum = GetParentSpectrumForFacet(FacetTag);
	if (!ParentSpectrum.IsValid())
	{
		return 0.5f;
	}

	const float Base = GetSpectrum(ParentSpectrum);
	const float* Offset = FacetOffsets.Find(FacetTag);
	const float EffectiveOffset = Offset ? FMath::Clamp(*Offset, -0.3f, 0.3f) : 0.0f;
	return FMath::Clamp(Base + EffectiveOffset, 0.0f, 1.0f);
}

// ============================================================================
// UUWPersonalityComponent
// ============================================================================

UUWPersonalityComponent::UUWPersonalityComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWPersonalityComponent::InitializeFromProfile(const FUWPersonalityProfile& InProfile)
{
	Profile = InProfile;
}

float UUWPersonalityComponent::GetSpectrum(FGameplayTag SpectrumTag) const
{
	return Profile.GetSpectrum(SpectrumTag);
}

float UUWPersonalityComponent::GetFacet(FGameplayTag FacetTag) const
{
	return Profile.GetFacet(FacetTag);
}
