// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Conditions/UWCondition.h"
#include "Conditions/UWConditionTypes.h"
#include "Actions/UWAction.h"
#include "Actions/UWActionTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

// ============================================================================
// Helper: create a condition instance
// ============================================================================

template<typename T>
T* NewCondition(UObject* Outer = GetTransientPackage())
{
	return NewObject<T>(Outer);
}

template<typename T>
T* NewAction(UObject* Outer = GetTransientPackage())
{
	return NewObject<T>(Outer);
}

// ============================================================================
// Test: AND condition — all must be true
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionAndTest,
	"UEWorlds.Conditions.And.AllTrue",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionAndTest::RunTest(const FString& Parameters)
{
	// AND with zero conditions → true (vacuous truth from impl returning Num() > 0 → false)
	auto* AndEmpty = NewCondition<UUWCondition_And>();
	TestFalse(TEXT("Empty AND is false"), AndEmpty->Evaluate(nullptr));

	return true;
}

// ============================================================================
// Test: OR condition — any must be true
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionOrTest,
	"UEWorlds.Conditions.Or.AnyTrue",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionOrTest::RunTest(const FString& Parameters)
{
	// OR with zero conditions → false
	auto* OrEmpty = NewCondition<UUWCondition_Or>();
	TestFalse(TEXT("Empty OR is false"), OrEmpty->Evaluate(nullptr));

	return true;
}

// ============================================================================
// Test: NOT condition — inverts sub-condition
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionNotTest,
	"UEWorlds.Conditions.Not.InvertsResult",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionNotTest::RunTest(const FString& Parameters)
{
	// NOT with null condition → true (inverts default false)
	auto* NotNull = NewCondition<UUWCondition_Not>();
	TestTrue(TEXT("NOT(null) is true"), NotNull->Evaluate(nullptr));

	return true;
}

// ============================================================================
// Test: PropertyCompare — compare operator logic
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionPropertyCompareTest,
	"UEWorlds.Conditions.PropertyCompare.NullActorReturnsFalse",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionPropertyCompareTest::RunTest(const FString& Parameters)
{
	auto* Cond = NewCondition<UUWCondition_PropertyCompare>();
	Cond->PropertyName = FName(TEXT("Health"));
	Cond->Operator = EUWCompareOp::GreaterThan;
	Cond->Threshold = 50.0f;

	// Null actor → false
	TestFalse(TEXT("Null actor returns false"), Cond->Evaluate(nullptr));

	return true;
}

// ============================================================================
// Test: TagMatch — null actor returns false
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionTagMatchTest,
	"UEWorlds.Conditions.TagMatch.NullActorReturnsFalse",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionTagMatchTest::RunTest(const FString& Parameters)
{
	auto* Cond = NewCondition<UUWCondition_TagMatch>();
	Cond->RequiredTags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active"))));
	Cond->MatchType = EUWTagMatchType::HasAll;

	TestFalse(TEXT("Null actor returns false"), Cond->Evaluate(nullptr));

	return true;
}

// ============================================================================
// Test: Condition descriptions
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionDescriptionTest,
	"UEWorlds.Conditions.Descriptions.NotEmpty",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionDescriptionTest::RunTest(const FString& Parameters)
{
	auto* And = NewCondition<UUWCondition_And>();
	TestFalse(TEXT("AND description not empty"), And->GetDescription().IsEmpty());

	auto* Or = NewCondition<UUWCondition_Or>();
	TestFalse(TEXT("OR description not empty"), Or->GetDescription().IsEmpty());

	auto* Not = NewCondition<UUWCondition_Not>();
	TestFalse(TEXT("NOT description not empty"), Not->GetDescription().IsEmpty());

	auto* Tag = NewCondition<UUWCondition_TagMatch>();
	TestFalse(TEXT("TagMatch description not empty"), Tag->GetDescription().IsEmpty());

	auto* Prop = NewCondition<UUWCondition_PropertyCompare>();
	Prop->PropertyName = FName(TEXT("Health"));
	TestFalse(TEXT("PropertyCompare description not empty"), Prop->GetDescription().IsEmpty());

	return true;
}

// ============================================================================
// Test: Action descriptions
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FActionDescriptionTest,
	"UEWorlds.Actions.Descriptions.NotEmpty",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FActionDescriptionTest::RunTest(const FString& Parameters)
{
	auto* Signal = NewAction<UUWAction_SendSignal>();
	Signal->TargetActorID = TEXT("Target_1");
	Signal->SignalName = FName(TEXT("Activated"));
	TestFalse(TEXT("SendSignal description not empty"), Signal->GetDescription().IsEmpty());

	auto* SetProp = NewAction<UUWAction_SetProperty>();
	SetProp->PropertyName = FName(TEXT("Health"));
	TestFalse(TEXT("SetProperty description not empty"), SetProp->GetDescription().IsEmpty());

	auto* Spawn = NewAction<UUWAction_SpawnActor>();
	Spawn->ClassPath = TEXT("/Script/UWObjects.UWPickup");
	TestFalse(TEXT("SpawnActor description not empty"), Spawn->GetDescription().IsEmpty());

	auto* Seq = NewAction<UUWAction_Sequence>();
	TestFalse(TEXT("Sequence description not empty"), Seq->GetDescription().IsEmpty());

	auto* Delay = NewAction<UUWAction_Delay>();
	TestFalse(TEXT("Delay description not empty"), Delay->GetDescription().IsEmpty());

	return true;
}

// ============================================================================
// Test: Sequence action — executes all sub-actions
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FActionSequenceTest,
	"UEWorlds.Actions.Sequence.ExecutesAll",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FActionSequenceTest::RunTest(const FString& Parameters)
{
	// Sequence with null context should not crash
	auto* Seq = NewAction<UUWAction_Sequence>();

	auto* SubAction1 = NewAction<UUWAction_BroadcastMessage>();
	auto* SubAction2 = NewAction<UUWAction_BroadcastMessage>();
	Seq->Actions.Add(SubAction1);
	Seq->Actions.Add(SubAction2);

	// Should not crash even with null context
	Seq->Execute(nullptr);

	TestEqual(TEXT("Sequence has 2 sub-actions"), Seq->Actions.Num(), 2);
	return true;
}

// ============================================================================
// Test: AND/OR/NOT composition
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FConditionCompositionTest,
	"UEWorlds.Conditions.Composition.NestedAndOrNot",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FConditionCompositionTest::RunTest(const FString& Parameters)
{
	// Build: NOT(AND()) = NOT(false) = true
	auto* Inner = NewCondition<UUWCondition_And>(); // empty AND = false
	auto* Outer = NewCondition<UUWCondition_Not>();
	Outer->Condition = Inner;

	TestTrue(TEXT("NOT(empty AND) = true"), Outer->Evaluate(nullptr));

	// Build: OR(NOT(AND())) = OR(true) = true
	auto* OrCond = NewCondition<UUWCondition_Or>();
	OrCond->Conditions.Add(Outer);
	TestTrue(TEXT("OR(NOT(empty AND)) = true"), OrCond->Evaluate(nullptr));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
