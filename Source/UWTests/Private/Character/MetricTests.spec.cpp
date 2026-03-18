// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Character/UWCharacterTypes.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

// --- FUWCharacterMetric struct tests ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMetricGetPercent,
	"UEWorlds.Character.Metrics.GetPercent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMetricGetPercent::RunTest(const FString& Parameters)
{
	FUWCharacterMetric Metric = UWTest::MakeMetric(TEXT("Health"), 75.0f, 100.0f);
	TestEqual(TEXT("75/100 = 0.75"), Metric.GetPercent(), 0.75f);

	FUWCharacterMetric ZeroMax = UWTest::MakeMetric(TEXT("Zero"), 50.0f, 0.0f);
	TestEqual(TEXT("Max=0 returns 0"), ZeroMax.GetPercent(), 0.0f);

	FUWCharacterMetric FullMetric = UWTest::MakeMetric(TEXT("Full"), 100.0f, 100.0f);
	TestEqual(TEXT("100/100 = 1.0"), FullMetric.GetPercent(), 1.0f);

	FUWCharacterMetric HalfMetric = UWTest::MakeMetric(TEXT("Half"), 50.0f, 200.0f);
	TestEqual(TEXT("50/200 = 0.25"), HalfMetric.GetPercent(), 0.25f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMetricIsEmpty,
	"UEWorlds.Character.Metrics.IsEmpty",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMetricIsEmpty::RunTest(const FString& Parameters)
{
	FUWCharacterMetric Full = UWTest::MakeMetric(TEXT("Health"), 100.0f, 100.0f);
	TestFalse(TEXT("Full metric is not empty"), Full.IsEmpty());

	FUWCharacterMetric Empty = UWTest::MakeMetric(TEXT("Health"), 0.0f, 100.0f);
	TestTrue(TEXT("Zero metric is empty"), Empty.IsEmpty());

	FUWCharacterMetric Negative = UWTest::MakeMetric(TEXT("Health"), -10.0f, 100.0f, 0.0f);
	TestTrue(TEXT("Negative metric is empty (below min)"), Negative.IsEmpty());

	FUWCharacterMetric AtMin = UWTest::MakeMetric(TEXT("Temp"), 10.0f, 100.0f, 10.0f);
	TestTrue(TEXT("Value at min is empty"), AtMin.IsEmpty());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMetricIsFull,
	"UEWorlds.Character.Metrics.IsFull",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMetricIsFull::RunTest(const FString& Parameters)
{
	FUWCharacterMetric Full = UWTest::MakeMetric(TEXT("Health"), 100.0f, 100.0f);
	TestTrue(TEXT("100/100 is full"), Full.IsFull());

	FUWCharacterMetric Partial = UWTest::MakeMetric(TEXT("Health"), 50.0f, 100.0f);
	TestFalse(TEXT("50/100 is not full"), Partial.IsFull());

	FUWCharacterMetric Over = UWTest::MakeMetric(TEXT("Health"), 150.0f, 100.0f);
	TestTrue(TEXT("150/100 is full (over max)"), Over.IsFull());

	return true;
}

// --- Modifier struct tests ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModifierDefaults,
	"UEWorlds.Character.Modifiers.DefaultValues",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FModifierDefaults::RunTest(const FString& Parameters)
{
	FUWActiveModifier Mod;
	TestEqual(TEXT("Default operation is Additive"), Mod.Operation, EUWModifierOp::Additive);
	TestEqual(TEXT("Default stack count is 1"), Mod.StackCount, 1);
	TestEqual(TEXT("Default priority is 0"), Mod.Priority, 0);
	TestEqual(TEXT("Default max stack is 0 (unlimited)"), Mod.MaxStackCount, 0);
	TestEqual(TEXT("Default time remaining is -1 (infinite)"), Mod.TimeRemaining, -1.0f);
	TestEqual(TEXT("Default modifier value is 0"), Mod.ModifierValue, 0.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModifierCreation,
	"UEWorlds.Character.Modifiers.HelperCreation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FModifierCreation::RunTest(const FString& Parameters)
{
	FUWActiveModifier Mod = UWTest::MakeModifier(
		TEXT("BonusDamage"), TEXT("Health"), EUWModifierOp::Multiplicative, 1.5f, 10, 3);

	TestEqual(TEXT("ID matches"), Mod.ModifierID, FName(TEXT("BonusDamage")));
	TestEqual(TEXT("Metric matches"), Mod.AffectedMetric, FName(TEXT("Health")));
	TestEqual(TEXT("Op is Multiplicative"), Mod.Operation, EUWModifierOp::Multiplicative);
	TestEqual(TEXT("Value is 1.5"), Mod.ModifierValue, 1.5f);
	TestEqual(TEXT("Priority is 10"), Mod.Priority, 10);
	TestEqual(TEXT("MaxStack is 3"), Mod.MaxStackCount, 3);

	return true;
}

// --- Modifier operation math tests (pure struct-level, no actor needed) ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModifierAdditiveCalc,
	"UEWorlds.Character.Modifiers.AdditiveCalculation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FModifierAdditiveCalc::RunTest(const FString& Parameters)
{
	TArray<FUWActiveModifier> Modifiers;
	Modifiers.Add(UWTest::MakeModifier(TEXT("Buff1"), TEXT("Health"), EUWModifierOp::Additive, 10.0f));
	Modifiers.Add(UWTest::MakeModifier(TEXT("Buff2"), TEXT("Health"), EUWModifierOp::Additive, 25.0f));

	float AdditiveSum = 0.0f;
	for (const FUWActiveModifier& Mod : Modifiers)
	{
		if (Mod.AffectedMetric == TEXT("Health") && Mod.Operation == EUWModifierOp::Additive)
		{
			AdditiveSum += Mod.ModifierValue * Mod.StackCount;
		}
	}

	TestEqual(TEXT("Additive sum: 10 + 25 = 35"), AdditiveSum, 35.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModifierMultiplicativeCalc,
	"UEWorlds.Character.Modifiers.MultiplicativeCalculation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FModifierMultiplicativeCalc::RunTest(const FString& Parameters)
{
	TArray<FUWActiveModifier> Modifiers;
	Modifiers.Add(UWTest::MakeModifier(TEXT("Buff1"), TEXT("Damage"), EUWModifierOp::Multiplicative, 1.5f));
	Modifiers.Add(UWTest::MakeModifier(TEXT("Buff2"), TEXT("Damage"), EUWModifierOp::Multiplicative, 2.0f));

	float Product = 1.0f;
	for (const FUWActiveModifier& Mod : Modifiers)
	{
		if (Mod.AffectedMetric == TEXT("Damage") && Mod.Operation == EUWModifierOp::Multiplicative)
		{
			Product *= Mod.ModifierValue;
		}
	}

	TestEqual(TEXT("Multiplicative product: 1.5 * 2.0 = 3.0"), Product, 3.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModifierOverrideCalc,
	"UEWorlds.Character.Modifiers.OverridePriorityResolution",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FModifierOverrideCalc::RunTest(const FString& Parameters)
{
	TArray<FUWActiveModifier> Modifiers;
	Modifiers.Add(UWTest::MakeModifier(TEXT("Low"), TEXT("Speed"), EUWModifierOp::Override, 100.0f, 1));
	Modifiers.Add(UWTest::MakeModifier(TEXT("High"), TEXT("Speed"), EUWModifierOp::Override, 200.0f, 10));
	Modifiers.Add(UWTest::MakeModifier(TEXT("Mid"), TEXT("Speed"), EUWModifierOp::Override, 150.0f, 5));

	float OverrideValue = 0.0f;
	int32 HighestPriority = INT_MIN;
	bool bHasOverride = false;

	for (const FUWActiveModifier& Mod : Modifiers)
	{
		if (Mod.AffectedMetric == TEXT("Speed") && Mod.Operation == EUWModifierOp::Override)
		{
			if (Mod.Priority > HighestPriority)
			{
				HighestPriority = Mod.Priority;
				OverrideValue = Mod.ModifierValue;
				bHasOverride = true;
			}
		}
	}

	TestTrue(TEXT("Has override"), bHasOverride);
	TestEqual(TEXT("Highest priority override wins (200.0 at priority 10)"), OverrideValue, 200.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModifierStackCount,
	"UEWorlds.Character.Modifiers.StackCountMultiplier",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FModifierStackCount::RunTest(const FString& Parameters)
{
	FUWActiveModifier Mod = UWTest::MakeModifier(TEXT("Poison"), TEXT("Health"), EUWModifierOp::Additive, -5.0f);
	Mod.StackCount = 3;

	float Total = Mod.ModifierValue * Mod.StackCount;
	TestEqual(TEXT("-5 * 3 stacks = -15"), Total, -15.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FModifierMixedOps,
	"UEWorlds.Character.Modifiers.MixedOperationsResolution",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FModifierMixedOps::RunTest(const FString& Parameters)
{
	// Simulate: Base 100, +20 additive, *1.5 multiplicative = (100 + 20) * 1.5 = 180
	TArray<FUWActiveModifier> Modifiers;
	Modifiers.Add(UWTest::MakeModifier(TEXT("Flat"), TEXT("Damage"), EUWModifierOp::Additive, 20.0f));
	Modifiers.Add(UWTest::MakeModifier(TEXT("Percent"), TEXT("Damage"), EUWModifierOp::Multiplicative, 1.5f));

	float BaseValue = 100.0f;
	float AdditiveSum = 0.0f;
	float MultiProduct = 1.0f;

	for (const FUWActiveModifier& Mod : Modifiers)
	{
		if (Mod.AffectedMetric != TEXT("Damage")) continue;
		switch (Mod.Operation)
		{
		case EUWModifierOp::Additive: AdditiveSum += Mod.ModifierValue * Mod.StackCount; break;
		case EUWModifierOp::Multiplicative: MultiProduct *= Mod.ModifierValue; break;
		default: break;
		}
	}

	float FinalValue = (BaseValue + AdditiveSum) * MultiProduct;
	TestEqual(TEXT("(100 + 20) * 1.5 = 180"), FinalValue, 180.0f);

	return true;
}

// --- Metric default values ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMetricDefaultValues,
	"UEWorlds.Character.Metrics.DefaultValues",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMetricDefaultValues::RunTest(const FString& Parameters)
{
	FUWCharacterMetric Metric;
	TestEqual(TEXT("Default current value"), Metric.CurrentValue, 100.0f);
	TestEqual(TEXT("Default max value"), Metric.MaxValue, 100.0f);
	TestEqual(TEXT("Default min value"), Metric.MinValue, 0.0f);
	TestEqual(TEXT("Default regen rate"), Metric.RegenRate, 0.0f);
	TestEqual(TEXT("Default regen delay"), Metric.RegenDelay, 0.0f);
	TestTrue(TEXT("Default replicated"), Metric.bReplicated);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
