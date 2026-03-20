// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Core/UWContentPool.h"
#include "Core/UWContentSelector.h"

#if WITH_DEV_AUTOMATION_TESTS

// Helper: create a content pool with tagged entries
static UUWContentPool* MakeTestPool()
{
	UUWContentPool* Pool = NewObject<UUWContentPool>();

	// Entry 0: Medieval Sword (weight 2)
	FUWContentEntry Sword;
	Sword.ClassPath = TEXT("/Script/UWInventory.Sword");
	Sword.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Weapon.Melee"))));
	Sword.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));
	Sword.Weight = 2.0f;
	Pool->Entries.Add(Sword);

	// Entry 1: Sci-fi Laser (weight 1)
	FUWContentEntry Laser;
	Laser.ClassPath = TEXT("/Script/UWInventory.Laser");
	Laser.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Weapon.Ranged"))));
	Laser.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.SciFi"))));
	Laser.Weight = 1.0f;
	Pool->Entries.Add(Laser);

	// Entry 2: Medieval Bow (weight 1)
	FUWContentEntry Bow;
	Bow.ClassPath = TEXT("/Script/UWInventory.Bow");
	Bow.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Weapon.Ranged"))));
	Bow.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));
	Bow.Weight = 1.0f;
	Pool->Entries.Add(Bow);

	// Entry 3: Health Potion (weight 3)
	FUWContentEntry Potion;
	Potion.ClassPath = TEXT("/Script/UWInventory.Potion");
	Potion.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Consumable.Health"))));
	Potion.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));
	Potion.Weight = 3.0f;
	Pool->Entries.Add(Potion);

	return Pool;
}

// ============================================================================
// Test: Query with required tags
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentQueryRequired,
	"UEWorlds.Core.ContentSelector.QueryRequired",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentQueryRequired::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();

	// Query: medieval weapons
	FGameplayTagContainer Required;
	Required.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));

	TArray<FUWContentEntry> Results = UUWContentSelector::Query(Pool, Required, FGameplayTagContainer());
	TestEqual(TEXT("3 medieval items"), Results.Num(), 3); // Sword, Bow, Potion

	return true;
}

// ============================================================================
// Test: Query with exclude tags
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentQueryExclude,
	"UEWorlds.Core.ContentSelector.QueryExclude",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentQueryExclude::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();

	// Query: all items except consumables
	FGameplayTagContainer Exclude;
	Exclude.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Consumable.Health"))));

	TArray<FUWContentEntry> Results = UUWContentSelector::Query(Pool, FGameplayTagContainer(), Exclude);
	TestEqual(TEXT("3 non-consumable items"), Results.Num(), 3); // Sword, Laser, Bow

	return true;
}

// ============================================================================
// Test: Weighted random always returns valid entry
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentRandomValid,
	"UEWorlds.Core.ContentSelector.RandomReturnsValid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentRandomValid::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();
	TArray<FUWContentEntry> All = UUWContentSelector::Query(Pool, FGameplayTagContainer(), FGameplayTagContainer());

	// Run multiple selections, all should be valid
	for (int32 i = 0; i < 20; ++i)
	{
		FUWContentEntry Selected = UUWContentSelector::SelectRandom(All);
		TestFalse(TEXT("ClassPath not empty"), Selected.ClassPath.IsEmpty());
	}

	return true;
}

// ============================================================================
// Test: SelectMultiple returns unique entries
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentMultipleUnique,
	"UEWorlds.Core.ContentSelector.SelectMultipleUnique",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentMultipleUnique::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();
	TArray<FUWContentEntry> All = UUWContentSelector::Query(Pool, FGameplayTagContainer(), FGameplayTagContainer());

	// Select 3 unique from 4 entries
	TArray<FUWContentEntry> Selected = UUWContentSelector::SelectMultiple(All, 3);
	TestEqual(TEXT("Got 3 entries"), Selected.Num(), 3);

	// All should have different class paths
	TSet<FString> Paths;
	for (const FUWContentEntry& Entry : Selected)
	{
		Paths.Add(Entry.ClassPath);
	}
	TestEqual(TEXT("All unique"), Paths.Num(), 3);

	return true;
}

// ============================================================================
// Test: Empty pool returns empty results
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentEmptyPool,
	"UEWorlds.Core.ContentSelector.EmptyPoolReturnsEmpty",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentEmptyPool::RunTest(const FString& Parameters)
{
	// Null pool
	TArray<FUWContentEntry> Results = UUWContentSelector::Query(nullptr, FGameplayTagContainer(), FGameplayTagContainer());
	TestEqual(TEXT("Null pool returns empty"), Results.Num(), 0);

	// Empty pool
	UUWContentPool* EmptyPool = NewObject<UUWContentPool>();
	Results = UUWContentSelector::Query(EmptyPool, FGameplayTagContainer(), FGameplayTagContainer());
	TestEqual(TEXT("Empty pool returns empty"), Results.Num(), 0);

	// SelectRandom from empty
	FUWContentEntry Empty = UUWContentSelector::SelectRandom(TArray<FUWContentEntry>());
	TestTrue(TEXT("Random from empty returns empty entry"), Empty.ClassPath.IsEmpty());

	return true;
}

// ============================================================================
// Test: SelectMultiple capped at pool size
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentMultipleCapped,
	"UEWorlds.Core.ContentSelector.SelectMultipleCapped",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentMultipleCapped::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();
	TArray<FUWContentEntry> All = UUWContentSelector::Query(Pool, FGameplayTagContainer(), FGameplayTagContainer());

	// Request more than available — should cap at pool size
	TArray<FUWContentEntry> Selected = UUWContentSelector::SelectMultiple(All, 100);
	TestEqual(TEXT("Capped at pool size"), Selected.Num(), All.Num());

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
