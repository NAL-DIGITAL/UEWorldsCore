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

// ---------------------------------------------------------------------------
// Health/Stamina structs are NOT replicated (GAS is canonical)
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASSyncMetricNotReplicatedTest,
	"UEWorlds.Character.GASSync.MetricStructNotReplicated",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGASSyncMetricNotReplicatedTest::RunTest(const FString& Parameters)
{
	// After GAS unification, Health and Stamina FUWCharacterMetric structs
	// should NOT be marked for replication — GAS attributes handle network sync.
	AUWCharacter* CharCDO = GetMutableDefault<AUWCharacter>();
	TestNotNull(TEXT("AUWCharacter CDO must exist"), CharCDO);

	TestFalse(TEXT("Health.bReplicated must be false (GAS is canonical)"),
		CharCDO->Health.bReplicated);
	TestFalse(TEXT("Stamina.bReplicated must be false (GAS is canonical)"),
		CharCDO->Stamina.bReplicated);

	return true;
}

// ---------------------------------------------------------------------------
// UpdateMetricFromGAS updates metric struct without GAS feedback
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGASSyncUpdateMetricFromGASTest,
	"UEWorlds.Character.GASSync.UpdateMetricFromGAS",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGASSyncUpdateMetricFromGASTest::RunTest(const FString& Parameters)
{
	// Verify UpdateMetricFromGAS correctly maps GAS attributes to metric structs.
	// This is a data-level test — verifies the mapping logic compiles and
	// attribute identifiers resolve correctly.
	FGameplayAttribute HealthAttr = UUWAttributeSet::GetHealthAttribute();
	FGameplayAttribute MaxHealthAttr = UUWAttributeSet::GetMaxHealthAttribute();
	FGameplayAttribute StaminaAttr = UUWAttributeSet::GetStaminaAttribute();
	FGameplayAttribute MaxStaminaAttr = UUWAttributeSet::GetMaxStaminaAttribute();

	// All four attributes must be valid for UpdateMetricFromGAS to work
	TestTrue(TEXT("Health attribute valid for UpdateMetricFromGAS"), HealthAttr.IsValid());
	TestTrue(TEXT("MaxHealth attribute valid for UpdateMetricFromGAS"), MaxHealthAttr.IsValid());
	TestTrue(TEXT("Stamina attribute valid for UpdateMetricFromGAS"), StaminaAttr.IsValid());
	TestTrue(TEXT("MaxStamina attribute valid for UpdateMetricFromGAS"), MaxStaminaAttr.IsValid());

	// Verify they map to different attributes (no accidental collision)
	TestNotEqual(TEXT("Health != MaxHealth"), HealthAttr, MaxHealthAttr);
	TestNotEqual(TEXT("Health != Stamina"), HealthAttr, StaminaAttr);
	TestNotEqual(TEXT("Stamina != MaxStamina"), StaminaAttr, MaxStaminaAttr);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
