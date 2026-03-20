// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AI/UWSmartLocationTypes.h"
#include "AI/UWAmbientRuleSet.h"

#if WITH_DEV_AUTOMATION_TESTS

// =============================================================================
// Spec: Basic tuple space operations
// =============================================================================
BEGIN_DEFINE_SPEC(FTupleSpaceBasicSpec, "UEWorlds.AI.TupleSpace.Basic",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FTupleSpaceBasicSpec)

void FTupleSpaceBasicSpec::Define()
{
	It(TEXT("Add and Query returns matching tuple"), [this]()
	{
		FUWTupleSpace Space;
		FUWTuple Seat = FUWTuple::Make(FName("seat"), {FName("chair1")});
		Space.Add(Seat);

		TArray<FUWTuple> Results = Space.Query(FName("seat"), {FName("chair1")});
		TestEqual(TEXT("One result"), Results.Num(), 1);
		TestTrue(TEXT("Matches added tuple"), Results[0] == Seat);
	});

	It(TEXT("Query with wildcard matches any arg"), [this]()
	{
		FUWTupleSpace Space;
		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));
		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair2")}));
		Space.Add(FUWTuple::Make(FName("counter"), {FName("bar1")}));

		// Wildcard: NAME_None matches any value
		TArray<FUWTuple> Results = Space.Query(FName("seat"), {NAME_None});
		TestEqual(TEXT("Two seat results"), Results.Num(), 2);
	});

	It(TEXT("Remove eliminates specific tuple"), [this]()
	{
		FUWTupleSpace Space;
		FUWTuple Seat1 = FUWTuple::Make(FName("seat"), {FName("chair1")});
		FUWTuple Seat2 = FUWTuple::Make(FName("seat"), {FName("chair2")});
		Space.Add(Seat1);
		Space.Add(Seat2);

		const bool bRemoved = Space.Remove(Seat1);
		TestTrue(TEXT("Remove returned true"), bRemoved);
		TestFalse(TEXT("chair1 no longer present"), Space.Contains(FName("seat"), {FName("chair1")}));
		TestTrue(TEXT("chair2 still present"), Space.Contains(FName("seat"), {FName("chair2")}));
	});

	It(TEXT("Contains returns true for existing, false for missing"), [this]()
	{
		FUWTupleSpace Space;
		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));

		TestTrue(TEXT("Existing tuple found"), Space.Contains(FName("seat"), {FName("chair1")}));
		TestFalse(TEXT("Missing tuple not found"), Space.Contains(FName("seat"), {FName("chair99")}));
		TestFalse(TEXT("Missing predicate not found"), Space.Contains(FName("table"), {FName("chair1")}));
	});

	It(TEXT("Clear empties all tuples"), [this]()
	{
		FUWTupleSpace Space;
		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));
		Space.Add(FUWTuple::Make(FName("counter"), {FName("bar1")}));
		TestEqual(TEXT("Two tuples before clear"), Space.Num(), 2);

		Space.Clear();
		TestEqual(TEXT("Zero tuples after clear"), Space.Num(), 0);
	});

	It(TEXT("Num returns correct count"), [this]()
	{
		FUWTupleSpace Space;
		TestEqual(TEXT("Empty space"), Space.Num(), 0);

		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));
		TestEqual(TEXT("One tuple"), Space.Num(), 1);

		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair2")}));
		TestEqual(TEXT("Two tuples"), Space.Num(), 2);

		Space.Add(FUWTuple::Make(FName("reserved"), {FName("chair1"), FName("npc1")}));
		TestEqual(TEXT("Three tuples"), Space.Num(), 3);
	});
}

// =============================================================================
// Spec: Predicate evaluation
// =============================================================================
BEGIN_DEFINE_SPEC(FTupleSpacePredicatesSpec, "UEWorlds.AI.TupleSpace.Predicates",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FTupleSpacePredicatesSpec)

void FTupleSpacePredicatesSpec::Define()
{
	It(TEXT("EvaluatePredicate positive match returns true"), [this]()
	{
		FUWTupleSpace Space;
		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));

		FUWTuplePredicate Pred;
		Pred.Predicate = FName("seat");
		Pred.ArgPattern = {FName("chair1")};
		Pred.bNegated = false;

		TestTrue(TEXT("Positive match"), Space.EvaluatePredicate(Pred));
	});

	It(TEXT("EvaluatePredicate positive mismatch returns false"), [this]()
	{
		FUWTupleSpace Space;
		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));

		FUWTuplePredicate Pred;
		Pred.Predicate = FName("seat");
		Pred.ArgPattern = {FName("chair99")};
		Pred.bNegated = false;

		TestFalse(TEXT("Positive mismatch"), Space.EvaluatePredicate(Pred));
	});

	It(TEXT("EvaluatePredicate negated match returns false"), [this]()
	{
		FUWTupleSpace Space;
		Space.Add(FUWTuple::Make(FName("reserved"), {FName("chair1"), FName("npc1")}));

		FUWTuplePredicate Pred;
		Pred.Predicate = FName("reserved");
		Pred.ArgPattern = {FName("chair1"), NAME_None}; // wildcard for NPC
		Pred.bNegated = true;

		TestFalse(TEXT("Negated match returns false"), Space.EvaluatePredicate(Pred));
	});

	It(TEXT("EvaluatePredicate negated mismatch returns true"), [this]()
	{
		FUWTupleSpace Space;
		// No "reserved" tuples in space

		FUWTuplePredicate Pred;
		Pred.Predicate = FName("reserved");
		Pred.ArgPattern = {FName("chair1"), NAME_None};
		Pred.bNegated = true;

		TestTrue(TEXT("Negated mismatch returns true"), Space.EvaluatePredicate(Pred));
	});

	It(TEXT("EvaluateAll conjunction succeeds when all match"), [this]()
	{
		FUWTupleSpace Space;
		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));
		Space.Add(FUWTuple::Make(FName("idle"), {FName("npc1")}));

		TArray<FUWTuplePredicate> Preds;

		FUWTuplePredicate P1;
		P1.Predicate = FName("seat");
		P1.ArgPattern = {NAME_None};
		P1.bNegated = false;
		Preds.Add(P1);

		FUWTuplePredicate P2;
		P2.Predicate = FName("idle");
		P2.ArgPattern = {FName("npc1")};
		P2.bNegated = false;
		Preds.Add(P2);

		TestTrue(TEXT("All predicates pass"), Space.EvaluateAll(Preds));
	});

	It(TEXT("EvaluateAll conjunction fails when one fails"), [this]()
	{
		FUWTupleSpace Space;
		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));
		// No "idle" tuple

		TArray<FUWTuplePredicate> Preds;

		FUWTuplePredicate P1;
		P1.Predicate = FName("seat");
		P1.ArgPattern = {NAME_None};
		P1.bNegated = false;
		Preds.Add(P1);

		FUWTuplePredicate P2;
		P2.Predicate = FName("idle");
		P2.ArgPattern = {FName("npc1")};
		P2.bNegated = false;
		Preds.Add(P2);

		TestFalse(TEXT("Conjunction fails with missing tuple"), Space.EvaluateAll(Preds));
	});
}

// =============================================================================
// Spec: Rule matching via UUWAmbientRuleSet
// =============================================================================
BEGIN_DEFINE_SPEC(FTupleSpaceRuleMatchingSpec, "UEWorlds.AI.TupleSpace.RuleMatching",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FTupleSpaceRuleMatchingSpec)

void FTupleSpaceRuleMatchingSpec::Define()
{
	It(TEXT("FindMatchingRule returns highest priority match"), [this]()
	{
		UUWAmbientRuleSet* RuleSet = NewObject<UUWAmbientRuleSet>();

		// Low priority rule: sit if seat available
		FUWAmbientRule LowRule;
		LowRule.RoleTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Role.Sitter"), false);
		LowRule.StateName = NAME_None;
		LowRule.Priority = 10;
		FUWTuplePredicate SeatPred;
		SeatPred.Predicate = FName("seat");
		SeatPred.ArgPattern = {NAME_None};
		SeatPred.bNegated = false;
		LowRule.Preconditions.Add(SeatPred);
		LowRule.ActionTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Action.Sit"), false);

		// High priority rule: also requires seat available
		FUWAmbientRule HighRule;
		HighRule.RoleTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Role.Sitter"), false);
		HighRule.StateName = NAME_None;
		HighRule.Priority = 50;
		HighRule.Preconditions.Add(SeatPred);
		HighRule.ActionTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Action.Dance"), false);

		// Add low first, high second — FindMatchingRule should still pick high
		RuleSet->Rules.Add(LowRule);
		RuleSet->Rules.Add(HighRule);

		FUWTupleSpace Space;
		Space.Add(FUWTuple::Make(FName("seat"), {FName("chair1")}));

		const FGameplayTag SitterRole = FGameplayTag::RequestGameplayTag(FName("UW.AI.Role.Sitter"), false);
		const FUWAmbientRule* Match = RuleSet->FindMatchingRule(SitterRole, NAME_None, Space);

		TestNotNull(TEXT("Found a match"), Match);
		if (Match)
		{
			TestEqual(TEXT("Highest priority selected"), Match->Priority, 50);
			TestTrue(TEXT("Correct action tag"), Match->ActionTag == HighRule.ActionTag);
		}
	});

	It(TEXT("FindMatchingRule returns nullptr when no preconditions met"), [this]()
	{
		UUWAmbientRuleSet* RuleSet = NewObject<UUWAmbientRuleSet>();

		FUWAmbientRule Rule;
		Rule.RoleTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Role.Sitter"), false);
		Rule.StateName = NAME_None;
		Rule.Priority = 10;
		FUWTuplePredicate SeatPred;
		SeatPred.Predicate = FName("seat");
		SeatPred.ArgPattern = {NAME_None};
		SeatPred.bNegated = false;
		Rule.Preconditions.Add(SeatPred);

		RuleSet->Rules.Add(Rule);

		// Empty tuple space — no seats
		FUWTupleSpace Space;

		const FGameplayTag SitterRole = FGameplayTag::RequestGameplayTag(FName("UW.AI.Role.Sitter"), false);
		const FUWAmbientRule* Match = RuleSet->FindMatchingRule(SitterRole, NAME_None, Space);

		TestNull(TEXT("No match when preconditions fail"), Match);
	});

	It(TEXT("FindMatchingRule filters by role and state"), [this]()
	{
		UUWAmbientRuleSet* RuleSet = NewObject<UUWAmbientRuleSet>();

		// Rule for "sitter" role in "idle" state
		FUWAmbientRule SitterIdleRule;
		SitterIdleRule.RoleTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Role.Sitter"), false);
		SitterIdleRule.StateName = FName("idle");
		SitterIdleRule.Priority = 10;
		SitterIdleRule.ActionTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Action.Sit"), false);
		// No preconditions — always matches if role+state correct

		// Rule for "talker" role — different role
		FUWAmbientRule TalkerRule;
		TalkerRule.RoleTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Role.Talker"), false);
		TalkerRule.StateName = NAME_None;
		TalkerRule.Priority = 20;
		TalkerRule.ActionTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Action.Talk"), false);

		// Rule for "sitter" role in "sitting" state
		FUWAmbientRule SitterSittingRule;
		SitterSittingRule.RoleTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Role.Sitter"), false);
		SitterSittingRule.StateName = FName("sitting");
		SitterSittingRule.Priority = 15;
		SitterSittingRule.ActionTag = FGameplayTag::RequestGameplayTag(FName("UW.AI.Action.StandUp"), false);

		RuleSet->Rules.Add(SitterIdleRule);
		RuleSet->Rules.Add(TalkerRule);
		RuleSet->Rules.Add(SitterSittingRule);

		FUWTupleSpace Space;

		// Query as sitter in idle state — should match SitterIdleRule, not TalkerRule or SitterSittingRule
		const FGameplayTag SitterRole = FGameplayTag::RequestGameplayTag(FName("UW.AI.Role.Sitter"), false);
		const FUWAmbientRule* Match = RuleSet->FindMatchingRule(SitterRole, FName("idle"), Space);

		TestNotNull(TEXT("Found sitter idle match"), Match);
		if (Match)
		{
			TestTrue(TEXT("Correct action for sitter idle"),
				Match->ActionTag == SitterIdleRule.ActionTag);
		}

		// Query as sitter in "sitting" state — should match SitterSittingRule
		const FUWAmbientRule* SittingMatch = RuleSet->FindMatchingRule(SitterRole, FName("sitting"), Space);
		TestNotNull(TEXT("Found sitter sitting match"), SittingMatch);
		if (SittingMatch)
		{
			TestTrue(TEXT("Correct action for sitter sitting"),
				SittingMatch->ActionTag == SitterSittingRule.ActionTag);
		}

		// Query as sitter in "walking" state — no rule with that state, should return nullptr
		const FUWAmbientRule* WalkingMatch = RuleSet->FindMatchingRule(SitterRole, FName("walking"), Space);
		TestNull(TEXT("No match for walking state"), WalkingMatch);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
