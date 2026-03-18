// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GameplayTagsManager.h"
#include "Taxonomy/UWTaxonomyTags.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTaxonomyTagHierarchy,
	"UEWorlds.Taxonomy.TagHierarchy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTaxonomyTagHierarchy::RunTest(const FString& Parameters)
{
	// Verify taxonomy tag hierarchy exists via a known leaf tag
	FGameplayTag WallTag = FGameplayTag::RequestGameplayTag(
		TEXT("UW.Taxonomy.Category.Structure.Wall"), false);
	TestTrue(TEXT("UW.Taxonomy.Category.Structure.Wall exists"), WallTag.IsValid());

	// Verify parent matching: Wall should match the Structure parent
	FGameplayTag StructureParent = FGameplayTag::RequestGameplayTag(
		TEXT("UW.Taxonomy.Category.Structure"), false);
	if (WallTag.IsValid() && StructureParent.IsValid())
	{
		TestTrue(TEXT("Wall matches parent Structure query"), WallTag.MatchesTag(StructureParent));
	}

	// Verify multiple structure tags exist
	TestTrue(TEXT("Floor tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Structure.Floor"), false).IsValid());
	TestTrue(TEXT("Ceiling tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Structure.Ceiling"), false).IsValid());
	TestTrue(TEXT("Stairs tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Structure.Stairs"), false).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTaxonomyCategoryNatural,
	"UEWorlds.Taxonomy.CategoryNaturalExists",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTaxonomyCategoryNatural::RunTest(const FString& Parameters)
{
	// Vegetation
	TestTrue(TEXT("Tree tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Natural.Vegetation.Tree"), false).IsValid());
	TestTrue(TEXT("Bush tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Natural.Vegetation.Bush"), false).IsValid());
	TestTrue(TEXT("Flower tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Natural.Vegetation.Flower"), false).IsValid());
	TestTrue(TEXT("Grass tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Natural.Vegetation.Grass"), false).IsValid());

	// Rock
	TestTrue(TEXT("Boulder tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Natural.Rock.Boulder"), false).IsValid());

	// Terrain
	TestTrue(TEXT("Ground tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Natural.Terrain.Ground"), false).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTaxonomyCategoryFurniture,
	"UEWorlds.Taxonomy.CategoryFurnitureExists",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTaxonomyCategoryFurniture::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("Chair tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false).IsValid());
	TestTrue(TEXT("Table tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Table"), false).IsValid());
	TestTrue(TEXT("Bed tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Bed"), false).IsValid());
	TestTrue(TEXT("Shelf tag exists"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Shelf"), false).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTaxonomyAffordanceTags,
	"UEWorlds.Taxonomy.AffordanceTagsExist",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTaxonomyAffordanceTags::RunTest(const FString& Parameters)
{
	// Affordance tags (what an object CAN DO)
	TestTrue(TEXT("Openable affordance"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Openable"), false).IsValid());
	TestTrue(TEXT("Lockable affordance"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Lockable"), false).IsValid());
	TestTrue(TEXT("Breakable affordance"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Breakable"), false).IsValid());
	TestTrue(TEXT("Movable affordance"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Movable"), false).IsValid());
	TestTrue(TEXT("Sittable affordance"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Sittable"), false).IsValid());
	TestTrue(TEXT("Climbable affordance"),
		FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Climbable"), false).IsValid());

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTaxonomyTagContainerFiltering,
	"UEWorlds.Taxonomy.TagContainerFiltering",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FTaxonomyTagContainerFiltering::RunTest(const FString& Parameters)
{
	// Simulate classifying an object with multiple taxonomy tags
	FGameplayTagContainer ObjectTags;

	FGameplayTag ChairTag = FGameplayTag::RequestGameplayTag(
		TEXT("UW.Taxonomy.Category.Furniture.Chair"), false);
	FGameplayTag SittableTag = FGameplayTag::RequestGameplayTag(
		TEXT("UW.Affordance.Sittable"), false);

	if (ChairTag.IsValid()) ObjectTags.AddTag(ChairTag);
	if (SittableTag.IsValid()) ObjectTags.AddTag(SittableTag);

	// Query: does this object have any Furniture tag?
	FGameplayTag FurnitureParent = FGameplayTag::RequestGameplayTag(
		TEXT("UW.Taxonomy.Category.Furniture"), false);
	if (FurnitureParent.IsValid())
	{
		TestTrue(TEXT("Object matches Furniture query"), ObjectTags.HasTag(FurnitureParent));
	}

	// Query: does this object have Sittable affordance?
	if (SittableTag.IsValid())
	{
		TestTrue(TEXT("Object has Sittable affordance"), ObjectTags.HasTag(SittableTag));
	}

	// Query: does this object have Breakable affordance? (it shouldn't)
	FGameplayTag BreakableTag = FGameplayTag::RequestGameplayTag(
		TEXT("UW.Affordance.Breakable"), false);
	if (BreakableTag.IsValid())
	{
		TestFalse(TEXT("Chair does not have Breakable affordance"), ObjectTags.HasTag(BreakableTag));
	}

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
