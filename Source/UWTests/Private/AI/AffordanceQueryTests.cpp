// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "AI/UWAffordanceEnvQuery.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Actor.h"
#include "EnvironmentQuery/Contexts/EnvQueryContext_Querier.h"

#if WITH_DEV_AUTOMATION_TESTS

// Note: Full EQS execution tests require PIE with a populated world.
// These tests verify the generator class construction and configuration.

// ============================================================================
// Test: Generator class exists with correct defaults
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAffordanceQueryClassExists,
	"UEWorlds.AI.AffordanceQuery.ClassExists",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAffordanceQueryClassExists::RunTest(const FString& Parameters)
{
	UClass* GenClass = UUWAffordanceEnvQuery::StaticClass();
	TestNotNull(TEXT("Generator class exists"), GenClass);
	TestTrue(TEXT("Is EQS generator"), GenClass->IsChildOf(UEnvQueryGenerator::StaticClass()));

	auto* Gen = NewObject<UUWAffordanceEnvQuery>();
	TestNotNull(TEXT("Can instantiate"), Gen);
	TestEqual(TEXT("Default radius"), Gen->SearchRadius, 2000.0f);
	TestEqual(TEXT("Default item type is Actor"), static_cast<UClass*>(Gen->ItemType), UEnvQueryItemType_Actor::StaticClass());
	TestEqual(TEXT("Default search center"), static_cast<UClass*>(Gen->SearchCenter.Get()), UEnvQueryContext_Querier::StaticClass());

	return true;
}

// ============================================================================
// Test: Tag configuration
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAffordanceQueryTagConfig,
	"UEWorlds.AI.AffordanceQuery.TagConfiguration",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAffordanceQueryTagConfig::RunTest(const FString& Parameters)
{
	auto* Gen = NewObject<UUWAffordanceEnvQuery>();

	// Add affordance tags
	FGameplayTag SitTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active")), false);
	if (SitTag.IsValid())
	{
		Gen->RequiredAffordances.AddTag(SitTag);
		TestTrue(TEXT("Tag added to required"), Gen->RequiredAffordances.HasTag(SitTag));
		TestEqual(TEXT("One required tag"), Gen->RequiredAffordances.Num(), 1);
	}

	// Description should include tag info
	FText Title = Gen->GetDescriptionTitle();
	TestFalse(TEXT("Description not empty"), Title.IsEmpty());

	return true;
}

// ============================================================================
// Test: Exclusion tags work
// ============================================================================

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAffordanceQueryExclusion,
	"UEWorlds.AI.AffordanceQuery.ExclusionTags",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAffordanceQueryExclusion::RunTest(const FString& Parameters)
{
	auto* Gen = NewObject<UUWAffordanceEnvQuery>();
	TestEqual(TEXT("No excluded tags by default"), Gen->ExcludedTags.Num(), 0);

	FGameplayTag DisabledTag = FGameplayTag::RequestGameplayTag(FName(TEXT("UW.State.Primitive.Active")));
	Gen->ExcludedTags.AddTag(DisabledTag);
	TestEqual(TEXT("One excluded tag"), Gen->ExcludedTags.Num(), 1);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
