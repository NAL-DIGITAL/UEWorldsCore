// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Mutators/UWMutator.h"
#include "Mutators/UWMutatorTypes.h"
#include "Mutators/UWMutatorTags.h"

#if WITH_DEV_AUTOMATION_TESTS

// ============================================================================
// Test: Mutator compatibility check
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMutatorCompatibility,
	"UEWorlds.Gameplay.Mutator.CompatibilityCheck",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMutatorCompatibility::RunTest(const FString& Parameters)
{
	auto* LowGrav = NewObject<UUWMutator_LowGravity>();
	auto* Instagib = NewObject<UUWMutator_Instagib>();

	// By default, LowGravity and Instagib are compatible
	TestTrue(TEXT("LowGravity compatible with Instagib"), LowGrav->IsCompatibleWith(Instagib));
	TestTrue(TEXT("Instagib compatible with LowGravity"), Instagib->IsCompatibleWith(LowGrav));

	// Make them incompatible
	LowGrav->IncompatibleWith.AddTag(UWTags::Gameplay_Mutator_Instagib);
	TestFalse(TEXT("LowGravity now incompatible with Instagib"), LowGrav->IsCompatibleWith(Instagib));
	// Reverse direction also detects conflict
	TestFalse(TEXT("Instagib detects LowGravity incompatibility"), Instagib->IsCompatibleWith(LowGrav));

	return true;
}

// ============================================================================
// Test: Mutator tag initialization
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMutatorTagInit,
	"UEWorlds.Gameplay.Mutator.TagsInitialized",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMutatorTagInit::RunTest(const FString& Parameters)
{
	auto* LowGrav = NewObject<UUWMutator_LowGravity>();
	TestTrue(TEXT("LowGravity tag valid"), LowGrav->MutatorTag.IsValid());
	TestEqual(TEXT("LowGravity tag matches"), LowGrav->MutatorTag, UWTags::Gameplay_Mutator_LowGravity.GetTag());

	auto* Instagib = NewObject<UUWMutator_Instagib>();
	TestTrue(TEXT("Instagib tag valid"), Instagib->MutatorTag.IsValid());

	auto* DoubleSpeed = NewObject<UUWMutator_DoubleSpeed>();
	TestTrue(TEXT("DoubleSpeed tag valid"), DoubleSpeed->MutatorTag.IsValid());

	return true;
}

// ============================================================================
// Test: Instagib damage modification
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMutatorInstagibDamage,
	"UEWorlds.Gameplay.Mutator.InstagibMaxDamage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMutatorInstagibDamage::RunTest(const FString& Parameters)
{
	auto* Instagib = NewObject<UUWMutator_Instagib>();

	// Any positive damage becomes 9999
	float Damage = 10.0f;
	FGameplayTagContainer Tags;
	Instagib->ModifyDamage(Damage, Tags);
	TestTrue(TEXT("Damage amplified to 9999"), FMath::IsNearlyEqual(Damage, 9999.0f));

	// Zero damage stays zero
	float ZeroDamage = 0.0f;
	Instagib->ModifyDamage(ZeroDamage, Tags);
	TestTrue(TEXT("Zero damage unchanged"), FMath::IsNearlyEqual(ZeroDamage, 0.0f));

	return true;
}

// ============================================================================
// Test: Multiple mutators compose
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMutatorComposition,
	"UEWorlds.Gameplay.Mutator.MultipleCompose",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMutatorComposition::RunTest(const FString& Parameters)
{
	// Create mutators and verify they can all coexist
	auto* LowGrav = NewObject<UUWMutator_LowGravity>();
	auto* Instagib = NewObject<UUWMutator_Instagib>();
	auto* DoubleSpeed = NewObject<UUWMutator_DoubleSpeed>();

	TestTrue(TEXT("All three compatible"),
		LowGrav->IsCompatibleWith(Instagib) &&
		LowGrav->IsCompatibleWith(DoubleSpeed) &&
		Instagib->IsCompatibleWith(DoubleSpeed));

	// Verify damage passes through Instagib chain
	float Damage = 50.0f;
	FGameplayTagContainer Tags;
	LowGrav->ModifyDamage(Damage, Tags); // LowGravity doesn't modify damage
	Instagib->ModifyDamage(Damage, Tags); // Instagib amplifies to 9999
	TestTrue(TEXT("After chain: damage = 9999"), FMath::IsNearlyEqual(Damage, 9999.0f));

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
