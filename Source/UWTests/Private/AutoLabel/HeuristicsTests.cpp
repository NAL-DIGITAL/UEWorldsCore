// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Heuristics/UWMaterialDensityTable.h"
#include "Heuristics/UWAudioSurfaceMap.h"
#include "Heuristics/UWReactionRules.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelHeuristicsDensityLookup,
    "UEWorlds.AutoLabel.Heuristics.DensityLookup",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelHeuristicsDensityLookup::RunTest(const FString& Parameters)
{
    const FGameplayTag Wood = FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Wood"), false);
    const FGameplayTag Metal = FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Metal"), false);
    TestTrue(TEXT("Wood density < metal density"),
        UWAutoLabelMaterials::GetDensityKgPerM3(Wood) < UWAutoLabelMaterials::GetDensityKgPerM3(Metal));
    TestEqual(TEXT("Wood ~ 700"), UWAutoLabelMaterials::GetDensityKgPerM3(Wood), 700.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelHeuristicsAudioSurface,
    "UEWorlds.AutoLabel.Heuristics.AudioSurface",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelHeuristicsAudioSurface::RunTest(const FString& Parameters)
{
    const FGameplayTag Wood = FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Wood"), false);
    const FGameplayTag Surface = UWAutoLabelAudio::GetSurfaceTag(Wood);
    TestTrue(TEXT("Wood -> Wood surface tag"),
        Surface == FGameplayTag::RequestGameplayTag(TEXT("UW.Audio.Surface.Wood"), false));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelHeuristicsReactionsFlammable,
    "UEWorlds.AutoLabel.Heuristics.ReactionsFlammable",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelHeuristicsReactionsFlammable::RunTest(const FString& Parameters)
{
    FGameplayTagContainer Materials;
    Materials.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Wood"), false));
    FGameplayTagContainer Reactions = UWAutoLabelReactions::ForMaterials(Materials);
    TestTrue(TEXT("Wood -> Flammable"),
        Reactions.HasTagExact(FGameplayTag::RequestGameplayTag(TEXT("UW.Reaction.Flammable"), false)));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
