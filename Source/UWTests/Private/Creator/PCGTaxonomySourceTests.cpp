// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "PCG/UWPCGTaxonomySource.h"
#include "Core/UWContentPool.h"
#include "Core/UWContentSelector.h"

#if WITH_DEV_AUTOMATION_TESTS

// Note: Full PCG execution tests require PCG runtime. These tests verify
// the settings class and the content selection logic used by the node.

// Helper: create a test pool with tagged entries
static UUWContentPool* MakeTaxonomyTestPool()
{
	UUWContentPool* Pool = NewObject<UUWContentPool>();

	// Medieval tree
	FUWContentEntry Tree;
	Tree.ClassPath = TEXT("/Script/UWObjects.UWTree_Oak");
	Tree.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active"))));
	Tree.Weight = 3.0f;
	Pool->Entries.Add(Tree);

	// SciFi prop
	FUWContentEntry Prop;
	Prop.ClassPath = TEXT("/Script/UWObjects.UWProp_Console");
	Prop.Weight = 1.0f;
	Pool->Entries.Add(Prop);

	// Another entry with matching tag
	FUWContentEntry Bush;
	Bush.ClassPath = TEXT("/Script/UWObjects.UWBush");
	Bush.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active"))));
	Bush.Weight = 2.0f;
	Pool->Entries.Add(Bush);

	return Pool;
}

// ============================================================================
// Test: Settings class exists and has correct type
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPCGTaxonomySettingsClass,
	"UEWorlds.Creator.PCGTaxonomy.SettingsClassExists",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FPCGTaxonomySettingsClass::RunTest(const FString& Parameters)
{
	UClass* SettingsClass = UUWPCGTaxonomySourceSettings::StaticClass();
	TestNotNull(TEXT("Settings class exists"), SettingsClass);
	TestTrue(TEXT("Inherits UPCGSettings"), SettingsClass->IsChildOf(UPCGSettings::StaticClass()));

	auto* Settings = NewObject<UUWPCGTaxonomySourceSettings>();
	TestNotNull(TEXT("Can instantiate"), Settings);
	TestEqual(TEXT("MaxEntries default 0"), Settings->MaxEntries, 0);
	TestFalse(TEXT("bRandomSelect default false"), Settings->bRandomSelect);

	return true;
}

// ============================================================================
// Test: Content selection with required tags matches correctly
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPCGTaxonomyQueryFilter,
	"UEWorlds.Creator.PCGTaxonomy.QueryFiltersCorrectly",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FPCGTaxonomyQueryFilter::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTaxonomyTestPool();

	// Query for entries with UW.State.Primitive.Active tag
	FGameplayTagContainer Required;
	Required.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active"))));
	FGameplayTagContainer Exclude;

	TArray<FUWContentEntry> Matches = UUWContentSelector::Query(Pool, Required, Exclude);

	// Should match Tree and Bush (both have the tag), not Prop
	TestEqual(TEXT("2 entries match"), Matches.Num(), 2);

	bool bHasTree = false;
	bool bHasBush = false;
	for (const FUWContentEntry& Entry : Matches)
	{
		if (Entry.ClassPath.Contains(TEXT("Tree"))) bHasTree = true;
		if (Entry.ClassPath.Contains(TEXT("Bush"))) bHasBush = true;
	}
	TestTrue(TEXT("Tree matched"), bHasTree);
	TestTrue(TEXT("Bush matched"), bHasBush);

	return true;
}

// ============================================================================
// Test: Empty pool produces empty results
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPCGTaxonomyEmptyPool,
	"UEWorlds.Creator.PCGTaxonomy.EmptyPoolReturnsEmpty",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FPCGTaxonomyEmptyPool::RunTest(const FString& Parameters)
{
	auto* Pool = NewObject<UUWContentPool>();

	FGameplayTagContainer Required;
	Required.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active"))));
	FGameplayTagContainer Exclude;

	TArray<FUWContentEntry> Matches = UUWContentSelector::Query(Pool, Required, Exclude);
	TestEqual(TEXT("Empty pool = no matches"), Matches.Num(), 0);

	return true;
}

// ============================================================================
// Test: Output pin properties are defined
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPCGTaxonomyOutputPins,
	"UEWorlds.Creator.PCGTaxonomy.OutputPinsDefined",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FPCGTaxonomyOutputPins::RunTest(const FString& Parameters)
{
	auto* Settings = NewObject<UUWPCGTaxonomySourceSettings>();
	TArray<FPCGPinProperties> Pins = Settings->AllOutputPinProperties();

	TestEqual(TEXT("One output pin"), Pins.Num(), 1);
	if (Pins.Num() > 0)
	{
		TestTrue(TEXT("Output is point data"), (Pins[0].AllowedTypes & EPCGDataType::Point) != EPCGDataType::None);
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
