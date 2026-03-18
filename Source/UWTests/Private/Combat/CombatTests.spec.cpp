// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Character/UWCharacterTypes.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDamageMetricReduction,
	"UEWorlds.Combat.DamageReducesHealth",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDamageMetricReduction::RunTest(const FString& Parameters)
{
	FUWCharacterMetric Health = UWTest::MakeMetric(TEXT("Health"), 100.0f, 100.0f);

	// Simulate damage application
	float Damage = 30.0f;
	Health.CurrentValue = FMath::Clamp(Health.CurrentValue - Damage, Health.MinValue, Health.MaxValue);

	TestEqual(TEXT("Health after 30 damage = 70"), Health.CurrentValue, 70.0f);
	TestFalse(TEXT("Not empty after 30 damage"), Health.IsEmpty());

	// Lethal damage
	Health.CurrentValue = FMath::Clamp(Health.CurrentValue - 100.0f, Health.MinValue, Health.MaxValue);
	TestEqual(TEXT("Health clamped to 0"), Health.CurrentValue, 0.0f);
	TestTrue(TEXT("Empty after lethal damage"), Health.IsEmpty());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHealingMetricIncrease,
	"UEWorlds.Combat.HealingIncreasesHealth",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FHealingMetricIncrease::RunTest(const FString& Parameters)
{
	FUWCharacterMetric Health = UWTest::MakeMetric(TEXT("Health"), 50.0f, 100.0f);

	float Heal = 30.0f;
	Health.CurrentValue = FMath::Clamp(Health.CurrentValue + Heal, Health.MinValue, Health.MaxValue);
	TestEqual(TEXT("Health after 30 heal = 80"), Health.CurrentValue, 80.0f);

	// Overheal clamped
	Health.CurrentValue = FMath::Clamp(Health.CurrentValue + 100.0f, Health.MinValue, Health.MaxValue);
	TestEqual(TEXT("Health clamped to max 100"), Health.CurrentValue, 100.0f);
	TestTrue(TEXT("Full after overheal"), Health.IsFull());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDamageWithModifiers,
	"UEWorlds.Combat.DamageWithModifierStack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDamageWithModifiers::RunTest(const FString& Parameters)
{
	// Base damage 50, +10 additive bonus, *1.5 multiplicative
	float BaseDamage = 50.0f;

	TArray<FUWActiveModifier> DamageMods;
	DamageMods.Add(UWTest::MakeModifier(TEXT("Sharpness"), TEXT("Damage"), EUWModifierOp::Additive, 10.0f));
	DamageMods.Add(UWTest::MakeModifier(TEXT("CritBonus"), TEXT("Damage"), EUWModifierOp::Multiplicative, 1.5f));

	float AdditiveSum = 0.0f;
	float MultiProduct = 1.0f;

	for (const FUWActiveModifier& Mod : DamageMods)
	{
		if (Mod.AffectedMetric != TEXT("Damage")) continue;
		switch (Mod.Operation)
		{
		case EUWModifierOp::Additive:
			AdditiveSum += Mod.ModifierValue * Mod.StackCount;
			break;
		case EUWModifierOp::Multiplicative:
			MultiProduct *= Mod.ModifierValue;
			break;
		default:
			break;
		}
	}

	float FinalDamage = (BaseDamage + AdditiveSum) * MultiProduct;
	TestEqual(TEXT("(50 + 10) * 1.5 = 90"), FinalDamage, 90.0f);

	// Apply to health
	FUWCharacterMetric Health = UWTest::MakeMetric(TEXT("Health"), 100.0f, 100.0f);
	Health.CurrentValue = FMath::Clamp(Health.CurrentValue - FinalDamage, Health.MinValue, Health.MaxValue);
	TestEqual(TEXT("Health after 90 damage = 10"), Health.CurrentValue, 10.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDamageClampToMin,
	"UEWorlds.Combat.DamageClampedToMinValue",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDamageClampToMin::RunTest(const FString& Parameters)
{
	FUWCharacterMetric Health = UWTest::MakeMetric(TEXT("Health"), 100.0f, 100.0f, 0.0f);

	// Apply massive damage
	Health.CurrentValue = FMath::Clamp(Health.CurrentValue - 9999.0f, Health.MinValue, Health.MaxValue);
	TestEqual(TEXT("Health clamped to min 0"), Health.CurrentValue, 0.0f);
	TestTrue(TEXT("Is empty"), Health.IsEmpty());

	// Cannot go below min even with negative min
	FUWCharacterMetric Temp = UWTest::MakeMetric(TEXT("Temperature"), 20.0f, 100.0f, -50.0f);
	Temp.CurrentValue = FMath::Clamp(Temp.CurrentValue - 200.0f, Temp.MinValue, Temp.MaxValue);
	TestEqual(TEXT("Temperature clamped to min -50"), Temp.CurrentValue, -50.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FArmorReductionCalc,
	"UEWorlds.Combat.ArmorReductionCalculation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FArmorReductionCalc::RunTest(const FString& Parameters)
{
	// Simulate armor: damage reduced by a multiplicative modifier < 1.0
	float IncomingDamage = 100.0f;

	FUWActiveModifier ArmorMod = UWTest::MakeModifier(
		TEXT("Armor"), TEXT("DamageReduction"), EUWModifierOp::Multiplicative, 0.7f);

	float ReducedDamage = IncomingDamage * ArmorMod.ModifierValue;
	TestEqual(TEXT("100 damage * 0.7 armor = 70 effective"), ReducedDamage, 70.0f);

	// Multiple armor sources stack multiplicatively
	FUWActiveModifier ShieldMod = UWTest::MakeModifier(
		TEXT("Shield"), TEXT("DamageReduction"), EUWModifierOp::Multiplicative, 0.5f);

	float TotalReduction = ArmorMod.ModifierValue * ShieldMod.ModifierValue;
	float FinalDamage = IncomingDamage * TotalReduction;
	TestEqual(TEXT("100 * 0.7 * 0.5 = 35"), FinalDamage, 35.0f);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
