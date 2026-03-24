// Copyright NALWorlds Team. All Rights Reserved.

#include "Feedback/UWJuiceProfile.h"

TArray<FUWFeedbackRule> UUWJuiceProfile::GetRulesForTag(FGameplayTag EventTag) const
{
	TArray<FUWFeedbackRule> MatchingRules;

	if (!bEnabled || !EventTag.IsValid())
	{
		return MatchingRules;
	}

	for (const FUWFeedbackRule& Rule : Rules)
	{
		if (!Rule.TriggerTag.IsValid())
		{
			continue;
		}

		// Hierarchical match: the event tag matches if it IS the rule tag or is a child of it.
		// e.g. Rule tag UW.Event.Combat matches event UW.Event.Combat.Kill.
		if (EventTag.MatchesTag(Rule.TriggerTag))
		{
			MatchingRules.Add(Rule);
		}
	}

	return MatchingRules;
}

const FUWFeedbackRule* UUWJuiceProfile::FindRule(FGameplayTag EventTag) const
{
	if (!bEnabled || !EventTag.IsValid())
	{
		return nullptr;
	}

	// Return the first matching rule — profile order is priority order.
	// Prefer exact matches over parent matches: scan for exact first, then hierarchical.
	for (const FUWFeedbackRule& Rule : Rules)
	{
		if (Rule.TriggerTag == EventTag)
		{
			return &Rule;
		}
	}

	for (const FUWFeedbackRule& Rule : Rules)
	{
		if (Rule.TriggerTag.IsValid() && EventTag.MatchesTag(Rule.TriggerTag))
		{
			return &Rule;
		}
	}

	return nullptr;
}

FPrimaryAssetId UUWJuiceProfile::GetPrimaryAssetId() const
{
	return FPrimaryAssetId(FPrimaryAssetType(TEXT("JuiceProfile")), GetFName());
}
