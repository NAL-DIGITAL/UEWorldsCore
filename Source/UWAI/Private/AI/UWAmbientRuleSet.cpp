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

		// Filter by role. FUWAmbientRule::RoleTag is "which role can execute this rule" and
		// the argument is the participant's own role, so the test is: a rule with no role
		// is open to anyone, otherwise the participant's role must BE the rule's role or a
		// more specific one (Role.Sitter.Bar may run a Role.Sitter rule, not the reverse).
		//
		// Two bugs lived in the previous line. It required RoleTag.IsValid(), so a
		// participant with no role skipped the check entirely and could run every role's
		// rules; and it asked Rule.RoleTag.MatchesTag(RoleTag), which is the containment
		// the wrong way round - a narrow rule fired for a participant with a broad role.
		if (Rule.RoleTag.IsValid() && !RoleTag.MatchesTag(Rule.RoleTag))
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
