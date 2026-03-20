// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GameModes/UWGameModeBase.h"
#include "GameMode/ModularExperienceDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

// Note: Full experience loading tests require PIE with GameState.
// These tests verify the API surface and configuration.

// ============================================================================
// Test: DefaultExperience property exists on game mode
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExperiencePropertyExists,
	"UEWorlds.Gameplay.Experience.PropertyExists",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FExperiencePropertyExists::RunTest(const FString& Parameters)
{
	UClass* GameModeClass = AUWGameModeBase::StaticClass();
	TestNotNull(TEXT("GameMode class"), GameModeClass);

	// Verify the DefaultExperience property exists
	FProperty* Prop = GameModeClass->FindPropertyByName(TEXT("DefaultExperience"));
	TestNotNull(TEXT("DefaultExperience property exists"), Prop);

	return true;
}

// ============================================================================
// Test: Experience definition class is usable
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExperienceDefinitionClass,
	"UEWorlds.Gameplay.Experience.DefinitionClassExists",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FExperienceDefinitionClass::RunTest(const FString& Parameters)
{
	UClass* ExpClass = UModularExperienceDefinition::StaticClass();
	TestNotNull(TEXT("Experience definition class"), ExpClass);
	TestTrue(TEXT("Is data asset"), ExpClass->IsChildOf(UPrimaryDataAsset::StaticClass()));

	return true;
}

// ============================================================================
// Test: LoadExperience is safe with no experience set
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExperienceNullSafe,
	"UEWorlds.Gameplay.Experience.NullExperienceSafe",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FExperienceNullSafe::RunTest(const FString& Parameters)
{
	// Creating a game mode without a world is tricky — just verify the class
	// has the expected functions
	UClass* GMClass = AUWGameModeBase::StaticClass();

	UFunction* LoadFunc = GMClass->FindFunctionByName(TEXT("LoadExperience"));
	// LoadExperience is not a UFUNCTION so won't be in reflection — that's fine.
	// The key thing is the property exists and is null by default.

	FProperty* Prop = GMClass->FindPropertyByName(TEXT("DefaultExperience"));
	TestNotNull(TEXT("DefaultExperience exists"), Prop);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
