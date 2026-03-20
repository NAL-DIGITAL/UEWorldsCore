// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Conditions/UWCondition.h"
#include "Conditions/UWConditionTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

// Note: Full integration tests (primitive + conditions + signal) require PIE.
// These tests verify the condition evaluation logic used for gating.

// ============================================================================
// Test: AreConditionsMet logic — empty conditions always pass
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionGateEmptyPasses,
	"UEWorlds.Primitives.ConditionGate.EmptyConditionsPass",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionGateEmptyPasses::RunTest(const FString& Parameters)
{
	// Simulate the AreConditionsMet logic with empty array
	TArray<TObjectPtr<UUWCondition>> Conditions;

	bool bResult = true;
	for (const UUWCondition* Cond : Conditions)
	{
		if (Cond && !Cond->Evaluate(nullptr))
		{
			bResult = false;
			break;
		}
	}
	TestTrue(TEXT("Empty conditions = always pass"), bResult);

	return true;
}

// ============================================================================
// Test: AND condition as gate — must pass all
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionGateAndBlocks,
	"UEWorlds.Primitives.ConditionGate.AndBlocksWhenFalse",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionGateAndBlocks::RunTest(const FString& Parameters)
{
	// Create conditions array with one PropertyCompare that will fail (null actor)
	TArray<TObjectPtr<UUWCondition>> Conditions;

	auto* Cond = NewObject<UUWCondition_PropertyCompare>();
	Cond->PropertyName = FName(TEXT("Health"));
	Cond->Operator = EUWCompareOp::GreaterThan;
	Cond->Threshold = 50.0f;
	Conditions.Add(Cond);

	// Simulate AreConditionsMet — with null context, PropertyCompare returns false
	bool bResult = true;
	for (const UUWCondition* C : Conditions)
	{
		if (C && !C->Evaluate(nullptr))
		{
			bResult = false;
			break;
		}
	}
	TestFalse(TEXT("Condition blocks with null context"), bResult);

	return true;
}

// ============================================================================
// Test: TagMatch condition as gate
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionGateTagMatch,
	"UEWorlds.Primitives.ConditionGate.TagMatchGating",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionGateTagMatch::RunTest(const FString& Parameters)
{
	auto* TagCond = NewObject<UUWCondition_TagMatch>();
	TagCond->RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active"))));
	TagCond->MatchType = EUWTagMatchType::HasAll;

	// Null actor fails TagMatch
	TestFalse(TEXT("TagMatch fails with null"), TagCond->Evaluate(nullptr));

	// HasNone with null actor also fails (null = no tags, but the impl checks for null first)
	auto* NoneCond = NewObject<UUWCondition_TagMatch>();
	NoneCond->RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active"))));
	NoneCond->MatchType = EUWTagMatchType::HasNone;
	TestFalse(TEXT("HasNone also fails with null actor"), NoneCond->Evaluate(nullptr));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
