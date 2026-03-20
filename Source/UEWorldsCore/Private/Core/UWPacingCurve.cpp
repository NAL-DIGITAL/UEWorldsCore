// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWPacingCurve.h"
#include "Core/UWContentSelector.h"

FUWContentEntry UUWPacingCurve::SelectForProgress(
	const UUWContentPool* Pool,
	const FGameplayTagContainer& RequiredTags,
	const UUWPacingCurve* Curve,
	float Progress)
{
	if (!Pool || !Curve)
	{
		return FUWContentEntry();
	}

	// Get entries matching required tags (no exclude)
	TArray<FUWContentEntry> Candidates = UUWContentSelector::Query(
		Pool, RequiredTags, FGameplayTagContainer());

	if (Candidates.IsEmpty())
	{
		return FUWContentEntry();
	}

	// Evaluate desired intensity from the curve
	const FRichCurve* RichCurve = Curve->IntensityCurve.GetRichCurveConst();
	float DesiredIntensity = RichCurve ? RichCurve->Eval(Progress) : 0.5f;
	DesiredIntensity = FMath::Clamp(DesiredIntensity, 0.0f, 1.0f);

	const float EffectiveTolerance = FMath::Max(Curve->Tolerance, 0.01f);

	// Create weighted candidates: closer to desired intensity = higher weight
	TArray<FUWContentEntry> WeightedCandidates;
	for (const FUWContentEntry& Entry : Candidates)
	{
		FUWContentEntry Weighted = Entry;
		float Distance = FMath::Abs(Entry.IntensityScore - DesiredIntensity);
		Weighted.Weight = FMath::Max(0.01f, 1.0f - Distance / EffectiveTolerance);
		WeightedCandidates.Add(Weighted);
	}

	return UUWContentSelector::SelectRandom(WeightedCandidates);
}
