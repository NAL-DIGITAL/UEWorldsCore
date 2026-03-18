// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAffordanceRule.h"

const UUWAffordanceRule* UUWAffordanceRuleSet::FindBestMatch(
	const FGameplayTagContainer& NPCConditions,
	const FGameplayTagContainer& ObjectAffordances,
	const FGameplayTagContainer& ObjectProperties) const
{
	const UUWAffordanceRule* BestRule = nullptr;
	float BestScore = -1.0f;

	for (const TObjectPtr<UUWAffordanceRule>& Rule : Rules)
	{
		if (!Rule)
		{
			continue;
		}

		// NPC must have ALL condition tags
		if (!NPCConditions.HasAll(Rule->NPCConditionTags))
		{
			continue;
		}

		// Object must have ALL required affordances
		if (!ObjectAffordances.HasAll(Rule->RequiredAffordances))
		{
			continue;
		}

		// Object must NOT have ANY excluded properties
		if (Rule->ExcludedProperties.Num() > 0 && ObjectProperties.HasAny(Rule->ExcludedProperties))
		{
			continue;
		}

		// Base score is the rule's priority
		float Score = Rule->Priority;

		// Bonus for matching preferred properties
		if (Rule->PreferredProperties.Num() > 0)
		{
			int32 MatchCount = 0;
			for (const FGameplayTag& Tag : Rule->PreferredProperties)
			{
				if (ObjectProperties.HasTag(Tag))
				{
					++MatchCount;
				}
			}
			Score += static_cast<float>(MatchCount) * 0.1f;
		}

		if (Score > BestScore)
		{
			BestScore = Score;
			BestRule = Rule;
		}
	}

	return BestRule;
}
