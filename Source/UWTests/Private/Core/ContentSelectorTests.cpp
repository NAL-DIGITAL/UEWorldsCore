// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Core/UWContentPool.h"
#include "NativeGameplayTags.h"
#include "Core/UWContentSelector.h"
#include "Core/UWPacingCurve.h"

#if WITH_DEV_AUTOMATION_TESTS

// ── Why these tags are declared here ──
//
// This file used to ask for UW.Taxonomy.Item.* through RequestGameplayTag without anything
// ever having registered that branch. RequestGameplayTag defaults to ErrorIfNotFound, so
// each name cost one ensure (GameplayTagsManager.cpp, "must be loaded from config or
// registered as a native tag") and then returned an EMPTY tag - and FGameplayTagContainer
// ::AddTag drops an invalid tag silently. Every pool entry therefore carried no tags and
// every query asked for none, which UUWContentSelector reads as "no filter" and answers
// with the whole pool. Four of the six failures were "expected 3, got 4": the filter was
// not wrong, it was never applied.
//
// Declaring them here registers them for the test module only (UWTests is a DeveloperTool
// module, not shipped), which keeps the fixture readable without inventing a production
// taxonomy axis. Whether an item taxonomy belongs in UWTaxonomyTags.cpp is a separate,
// owner-level question; docs/TAG_TAXONOMY*.md has no Theme axis today.
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_TestItem_Weapon_Melee,     "UW.Taxonomy.Item.Weapon.Melee");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_TestItem_Weapon_Ranged,    "UW.Taxonomy.Item.Weapon.Ranged");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_TestItem_Consumable_Health, "UW.Taxonomy.Item.Consumable.Health");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_TestItem_Theme_Medieval,   "UW.Taxonomy.Item.Theme.Medieval");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_TestItem_Theme_SciFi,      "UW.Taxonomy.Item.Theme.SciFi");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_TestItem_Theme_Cyberpunk,  "UW.Taxonomy.Item.Theme.Cyberpunk");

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWContentSelectorTagsRegisteredTest,
	"UEWorlds.Core.ContentSelector.FixtureTagsAreRegistered",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FUWContentSelectorTagsRegisteredTest::RunTest(const FString& Parameters)
{
	// An unregistered tag is returned as an empty tag, and an empty required-tag container
	// matches every entry - so a typo here does not fail a filter, it disables it. This
	// test exists so that failure is loud and in one place.
	const TPair<const TCHAR*, FGameplayTag> Expected[] = {
		{ TEXT("UW.Taxonomy.Item.Weapon.Melee"),      TAG_TestItem_Weapon_Melee.GetTag() },
		{ TEXT("UW.Taxonomy.Item.Weapon.Ranged"),     TAG_TestItem_Weapon_Ranged.GetTag() },
		{ TEXT("UW.Taxonomy.Item.Consumable.Health"), TAG_TestItem_Consumable_Health.GetTag() },
		{ TEXT("UW.Taxonomy.Item.Theme.Medieval"),    TAG_TestItem_Theme_Medieval.GetTag() },
		{ TEXT("UW.Taxonomy.Item.Theme.SciFi"),       TAG_TestItem_Theme_SciFi.GetTag() },
		{ TEXT("UW.Taxonomy.Item.Theme.Cyberpunk"),   TAG_TestItem_Theme_Cyberpunk.GetTag() },
	};

	for (const TPair<const TCHAR*, FGameplayTag>& Pair : Expected)
	{
		TestTrue(FString::Printf(TEXT("%s is registered"), Pair.Key), Pair.Value.IsValid());
		TestEqual(FString::Printf(TEXT("%s resolves by name"), Pair.Key),
			FGameplayTag::RequestGameplayTag(FName(Pair.Key)), Pair.Value);
	}

	return true;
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

// ============================================================================
// Helper: create a pool with intensity scores for pacing tests
// ============================================================================

static UUWContentPool* MakeIntensityPool()
{
	UUWContentPool* Pool = NewObject<UUWContentPool>();

	// Entry 0: Calm ambient (intensity 0.1)
	FUWContentEntry Ambient;
	Ambient.ClassPath = TEXT("/Script/UWEnvironment.Ambient");
	Ambient.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));
	Ambient.Weight = 1.0f;
	Ambient.IntensityScore = 0.1f;
	Pool->Entries.Add(Ambient);

	// Entry 1: Mild encounter (intensity 0.4)
	FUWContentEntry Mild;
	Mild.ClassPath = TEXT("/Script/UWObjects.MildEncounter");
	Mild.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));
	Mild.Weight = 1.0f;
	Mild.IntensityScore = 0.4f;
	Pool->Entries.Add(Mild);

	// Entry 2: Boss fight (intensity 0.9)
	FUWContentEntry Boss;
	Boss.ClassPath = TEXT("/Script/UWObjects.BossFight");
	Boss.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));
	Boss.Weight = 1.0f;
	Boss.IntensityScore = 0.9f;
	Pool->Entries.Add(Boss);

	// Entry 3: Extreme (intensity 1.0)
	FUWContentEntry Extreme;
	Extreme.ClassPath = TEXT("/Script/UWObjects.Extreme");
	Extreme.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));
	Extreme.Weight = 1.0f;
	Extreme.IntensityScore = 1.0f;
	Pool->Entries.Add(Extreme);

	return Pool;
}

// ============================================================================
// Test: DrawFromDeck returns unique entries until exhausted then reshuffles
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentDeckNoRepeat,
	"UEWorlds.Core.ContentSelector.DeckNoRepeatThenReshuffle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentDeckNoRepeat::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();
	UUWContentSelector::ResetDeck(Pool);

	FGameplayTagContainer Empty;

	// Draw all 4 entries — should get each exactly once
	TSet<FString> FirstPass;
	for (int32 i = 0; i < 4; ++i)
	{
		FUWContentEntry Entry = UUWContentSelector::DrawFromDeck(Pool, Empty, Empty);
		TestFalse(TEXT("Entry has ClassPath"), Entry.ClassPath.IsEmpty());
		FirstPass.Add(Entry.ClassPath);
	}
	TestEqual(TEXT("4 unique entries in first pass"), FirstPass.Num(), 4);

	// Draw again — deck should reshuffle; we should get valid entries again
	TSet<FString> SecondPass;
	for (int32 i = 0; i < 4; ++i)
	{
		FUWContentEntry Entry = UUWContentSelector::DrawFromDeck(Pool, Empty, Empty);
		TestFalse(TEXT("Entry has ClassPath after reshuffle"), Entry.ClassPath.IsEmpty());
		SecondPass.Add(Entry.ClassPath);
	}
	TestEqual(TEXT("4 unique entries in second pass"), SecondPass.Num(), 4);

	UUWContentSelector::ResetDeck(Pool);
	return true;
}

// ============================================================================
// Test: QueryWithOptional prefers entries matching optional tags
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentQueryOptionalPrefers,
	"UEWorlds.Core.ContentSelector.QueryWithOptionalPrefers",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentQueryOptionalPrefers::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();

	// Required: medieval, Optional: ranged
	FGameplayTagContainer Required;
	Required.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));

	FGameplayTagContainer Optional;
	Optional.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Weapon.Ranged"))));

	TArray<FUWContentEntry> Results = UUWContentSelector::QueryWithOptional(
		Pool, Required, Optional, FGameplayTagContainer());

	// Should get only Bow (medieval + ranged), not Sword or Potion
	TestEqual(TEXT("1 entry matching optional"), Results.Num(), 1);
	if (Results.Num() > 0)
	{
		TestEqual(TEXT("Is Bow"), Results[0].ClassPath, TEXT("/Script/UWInventory.Bow"));
	}

	return true;
}

// ============================================================================
// Test: QueryWithOptional falls back when no optional match
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentQueryOptionalFallback,
	"UEWorlds.Core.ContentSelector.QueryWithOptionalFallback",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentQueryOptionalFallback::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();

	// Required: medieval, Optional: some tag no entry has
	FGameplayTagContainer Required;
	Required.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));

	FGameplayTagContainer Optional;
	Optional.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.SciFi"))));

	TArray<FUWContentEntry> Results = UUWContentSelector::QueryWithOptional(
		Pool, Required, Optional, FGameplayTagContainer());

	// No medieval entry has SciFi tag, so should fall back to all medieval entries
	TestEqual(TEXT("Falls back to 3 medieval entries"), Results.Num(), 3);

	return true;
}

// ============================================================================
// Test: ValidatePool reports missing tag combinations
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentValidateMissing,
	"UEWorlds.Core.ContentSelector.ValidatePoolReportsMissing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentValidateMissing::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();

	TArray<FGameplayTagContainer> Queries;

	// Query 0: Medieval (exists)
	FGameplayTagContainer MedievalQuery;
	MedievalQuery.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));
	Queries.Add(MedievalQuery);

	// Query 1: A tag that no entry has (should fail)
	FGameplayTagContainer MissingQuery;
	MissingQuery.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Cyberpunk"))));
	Queries.Add(MissingQuery);

	TArray<FString> Errors = UUWContentSelector::ValidatePool(Pool, Queries);

	TestEqual(TEXT("1 error for missing query"), Errors.Num(), 1);
	if (Errors.Num() > 0)
	{
		TestTrue(TEXT("Error mentions Query[1]"), Errors[0].Contains(TEXT("Query[1]")));
	}

	return true;
}

// ============================================================================
// Test: ValidatePool returns empty for fully covered pool
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentValidateCovered,
	"UEWorlds.Core.ContentSelector.ValidatePoolCovered",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentValidateCovered::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeTestPool();

	TArray<FGameplayTagContainer> Queries;

	FGameplayTagContainer Q1;
	Q1.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));
	Queries.Add(Q1);

	FGameplayTagContainer Q2;
	Q2.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.SciFi"))));
	Queries.Add(Q2);

	TArray<FString> Errors = UUWContentSelector::ValidatePool(Pool, Queries);
	TestEqual(TEXT("No errors — all queries covered"), Errors.Num(), 0);

	return true;
}

// ============================================================================
// Test: SelectForProgress returns high-intensity near curve peak
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentPacingHighIntensity,
	"UEWorlds.Core.ContentSelector.SelectForProgressHighIntensity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentPacingHighIntensity::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeIntensityPool();

	// Create a pacing curve that peaks at progress=0.8 (intensity=0.9)
	UUWPacingCurve* Curve = NewObject<UUWPacingCurve>();
	Curve->Tolerance = 0.15f;
	FRichCurve* RichCurve = Curve->IntensityCurve.GetRichCurve();
	RichCurve->AddKey(0.0f, 0.1f);
	RichCurve->AddKey(0.8f, 0.9f);
	RichCurve->AddKey(1.0f, 0.5f);

	FGameplayTagContainer Required;
	Required.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));

	// Sample at peak: progress=0.8, desired intensity=0.9
	// Run multiple times and count high-intensity picks
	int32 HighIntensityCount = 0;
	const int32 Iterations = 100;
	for (int32 i = 0; i < Iterations; ++i)
	{
		FUWContentEntry Entry = UUWPacingCurve::SelectForProgress(Pool, Required, Curve, 0.8f);
		if (Entry.IntensityScore >= 0.8f)
		{
			HighIntensityCount++;
		}
	}

	// With tolerance 0.15 and desired 0.9, the Boss (0.9) and Extreme (1.0) should dominate
	TestTrue(TEXT("High-intensity entries selected majority of time at peak"),
		HighIntensityCount > Iterations / 2);

	return true;
}

// ============================================================================
// Test: SelectForProgress returns low-intensity near curve trough
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FContentPacingLowIntensity,
	"UEWorlds.Core.ContentSelector.SelectForProgressLowIntensity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FContentPacingLowIntensity::RunTest(const FString& Parameters)
{
	UUWContentPool* Pool = MakeIntensityPool();

	// Create a pacing curve that is low at progress=0.0 (intensity=0.1)
	UUWPacingCurve* Curve = NewObject<UUWPacingCurve>();
	Curve->Tolerance = 0.15f;
	FRichCurve* RichCurve = Curve->IntensityCurve.GetRichCurve();
	RichCurve->AddKey(0.0f, 0.1f);
	RichCurve->AddKey(0.5f, 0.5f);
	RichCurve->AddKey(1.0f, 0.9f);

	FGameplayTagContainer Required;
	Required.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("UW.Taxonomy.Item.Theme.Medieval"))));

	// Sample at trough: progress=0.0, desired intensity=0.1
	int32 LowIntensityCount = 0;
	const int32 Iterations = 100;
	for (int32 i = 0; i < Iterations; ++i)
	{
		FUWContentEntry Entry = UUWPacingCurve::SelectForProgress(Pool, Required, Curve, 0.0f);
		if (Entry.IntensityScore <= 0.2f)
		{
			LowIntensityCount++;
		}
	}

	// With tolerance 0.15 and desired 0.1, the Ambient (0.1) should dominate
	TestTrue(TEXT("Low-intensity entries selected majority of time at trough"),
		LowIntensityCount > Iterations / 2);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
