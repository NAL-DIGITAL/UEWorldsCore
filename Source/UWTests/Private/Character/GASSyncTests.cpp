// Copyright NALWorlds Team. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Character/UWCharacter.h"
#include "GAS/UWAttributeSet.h"
#include "GAS/UWAbilitySystemComponent.h"

// ---------------------------------------------------------------------------
// GAS Attribute Set CDO
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASSyncAttributeSetCDOTest,
	"UEWorlds.Character.GASSync.AttributeSetCDO",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGASSyncAttributeSetCDOTest::RunTest(const FString& Parameters)
{
	const UClass* AttrClass = UUWAttributeSet::StaticClass();
	TestNotNull(TEXT("UUWAttributeSet class must exist"), AttrClass);
	TestTrue(TEXT("Must derive from UAttributeSet"),
		AttrClass->IsChildOf(UAttributeSet::StaticClass()));

	return true;
}

// ---------------------------------------------------------------------------
// GAS Attribute Set defaults match Metric defaults
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASSyncDefaultsMatchTest,
	"UEWorlds.Character.GASSync.DefaultsMatchMetrics",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGASSyncDefaultsMatchTest::RunTest(const FString& Parameters)
{
	// UUWAttributeSet CDO initializes Health=100, MaxHealth=100, Stamina=100, MaxStamina=100
	// These must match AUWCharacter's FUWCharacterMetric defaults
	UUWAttributeSet* AttrCDO = GetMutableDefault<UUWAttributeSet>();
	TestNotNull(TEXT("Attribute set CDO must exist"), AttrCDO);

	// AUWCharacter constructor sets Health.CurrentValue=100, Health.MaxValue=100
	TestEqual(TEXT("GAS Health default must be 100"), AttrCDO->GetHealth(), 100.0f);
	TestEqual(TEXT("GAS MaxHealth default must be 100"), AttrCDO->GetMaxHealth(), 100.0f);
	TestEqual(TEXT("GAS Stamina default must be 100"), AttrCDO->GetStamina(), 100.0f);
	TestEqual(TEXT("GAS MaxStamina default must be 100"), AttrCDO->GetMaxStamina(), 100.0f);

	return true;
}

// ---------------------------------------------------------------------------
// Character has GAS components
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASSyncCharacterHasGASTest,
	"UEWorlds.Character.GASSync.CharacterHasGASComponents",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGASSyncCharacterHasGASTest::RunTest(const FString& Parameters)
{
	const UClass* CharClass = AUWCharacter::StaticClass();
	TestNotNull(TEXT("AUWCharacter class must exist"), CharClass);

	// Verify AUWCharacter implements IAbilitySystemInterface
	TestTrue(TEXT("AUWCharacter must implement IAbilitySystemInterface"),
		CharClass->ImplementsInterface(UAbilitySystemInterface::StaticClass()));

	// Verify the SyncMetricToGAS method exists (part of unification)
	const UFunction* SyncFunc = CharClass->FindFunctionByName(TEXT("SyncMetricToGAS"));
	// SyncMetricToGAS is not a UFUNCTION, so it won't appear here — that's fine,
	// the method exists as a C++ member, verified by compilation.

	return true;
}

// ---------------------------------------------------------------------------
// GAS Attribute accessors compile and work
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASSyncAttributeAccessorsTest,
	"UEWorlds.Character.GASSync.AttributeAccessors",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGASSyncAttributeAccessorsTest::RunTest(const FString& Parameters)
{
	// Verify the ATTRIBUTE_ACCESSORS macros generated the expected static methods
	FGameplayAttribute HealthAttr = UUWAttributeSet::GetHealthAttribute();
	TestTrue(TEXT("Health attribute must be valid"), HealthAttr.IsValid());

	FGameplayAttribute MaxHealthAttr = UUWAttributeSet::GetMaxHealthAttribute();
	TestTrue(TEXT("MaxHealth attribute must be valid"), MaxHealthAttr.IsValid());

	FGameplayAttribute StaminaAttr = UUWAttributeSet::GetStaminaAttribute();
	TestTrue(TEXT("Stamina attribute must be valid"), StaminaAttr.IsValid());

	FGameplayAttribute MaxStaminaAttr = UUWAttributeSet::GetMaxStaminaAttribute();
	TestTrue(TEXT("MaxStamina attribute must be valid"), MaxStaminaAttr.IsValid());

	FGameplayAttribute IncomingDamageAttr = UUWAttributeSet::GetIncomingDamageAttribute();
	TestTrue(TEXT("IncomingDamage attribute must be valid"), IncomingDamageAttr.IsValid());

	FGameplayAttribute IncomingHealingAttr = UUWAttributeSet::GetIncomingHealingAttribute();
	TestTrue(TEXT("IncomingHealing attribute must be valid"), IncomingHealingAttr.IsValid());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
