// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAmbientRuleSet.h"

const FUWAmbientRule* UUWAmbientRuleSet::FindMatchingRule(
	const FGameplayTag& RoleTag,
	FName CurrentState,
	const FUWTupleSpace& TupleSpace) const
{
	// Build a sorted index by descending priority (stable sort preserves original order for ties)
	TArray<int32> SortedIndices;
	SortedIndices.Reserve(Rules.Num());
	for (int32 i = 0; i < Rules.Num(); ++i)
	{
		SortedIndices.Add(i);
	}

	SortedIndices.StableSort([this](int32 A, int32 B)
	{
		return Rules[A].Priority > Rules[B].Priority;
	});

	for (const int32 Index : SortedIndices)
	{
		const FUWAmbientRule& Rule = Rules[Index];

		// Filter by role: rule must match the queried role
		if (Rule.RoleTag.IsValid() && RoleTag.IsValid() && !Rule.RoleTag.MatchesTag(RoleTag))
		{
			continue;
		}

		// Filter by FSM state: NAME_None in the rule means "any state"
		if (Rule.StateName != NAME_None && Rule.StateName != CurrentState)
		{
			continue;
		}

		// Evaluate all preconditions against the tuple space
		if (!TupleSpace.EvaluateAll(Rule.Preconditions))
		{
			continue;
		}

		return &Rule;
	}

	return nullptr;
}
