// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "TagProfile/UWTagProfile.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelTagProfileMergeUpgradesConfidence,
    "UEWorlds.AutoLabel.TagProfile.MergeUpgradesConfidence",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelTagProfileMergeUpgradesConfidence::RunTest(const FString& Parameters)
{
    FUWTagProfile Profile;
    Profile.AssetPath = TEXT("/Game/Mesh.Mesh");

    FUWAxisProfile FromRule;
    FromRule.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    FromRule.Confidence = 0.5f;
    FromRule.Source = TEXT("rule");
    Profile.SetAxis(UWAutoLabelAxes::Taxonomy, FromRule, TEXT("Stage0"));

    FUWAxisProfile FromVision;
    FromVision.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    FromVision.Confidence = 0.9f;
    FromVision.Source = TEXT("siglip");
    Profile.SetAxis(UWAutoLabelAxes::Taxonomy, FromVision, TEXT("Stage1"));

    const FUWAxisProfile* Got = Profile.FindAxis(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Taxonomy axis present"), Got);
    if (Got)
    {
        TestEqual(TEXT("Confidence upgraded to vision value"), Got->Confidence, 0.9f);
        TestEqual(TEXT("Source is now siglip"), Got->Source, FName(TEXT("siglip")));
    }
    TestEqual(TEXT("Two provenance entries"), Profile.Provenance.Num(), 2);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelTagProfileMergeRespectsHumanOverride,
    "UEWorlds.AutoLabel.TagProfile.MergeRespectsHumanOverride",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelTagProfileMergeRespectsHumanOverride::RunTest(const FString& Parameters)
{
    FUWTagProfile Profile;
    FUWAxisProfile Human;
    Human.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Wood"), false));
    Human.Confidence = 1.0f;
    Human.Source = TEXT("human");
    Human.bHumanOverride = true;
    Profile.SetAxis(UWAutoLabelAxes::Material, Human, TEXT("Stage6"));

    FUWAxisProfile Vision;
    Vision.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Metal"), false));
    Vision.Confidence = 0.95f;
    Vision.Source = TEXT("molmo2");
    const bool bApplied = Profile.SetAxis(UWAutoLabelAxes::Material, Vision, TEXT("Stage2"));

    TestFalse(TEXT("Vision update rejected by human override"), bApplied);
    const FUWAxisProfile* Got = Profile.FindAxis(UWAutoLabelAxes::Material);
    TestNotNull(TEXT("Material axis still present"), Got);
    if (Got)
    {
        TestEqual(TEXT("Source still human"), Got->Source, FName(TEXT("human")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelTagProfileRequiresReviewWhenLowConfidence,
    "UEWorlds.AutoLabel.TagProfile.RequiresReviewWhenLowConfidence",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelTagProfileRequiresReviewWhenLowConfidence::RunTest(const FString& Parameters)
{
    FUWTagProfile Profile;
    FUWAxisProfile Low;
    Low.Confidence = 0.2f;
    Low.Source = TEXT("rule");
    Profile.SetAxis(UWAutoLabelAxes::Taxonomy, Low, TEXT("Stage0"));
    Profile.RecomputeReviewFlag(0.4f);
    TestTrue(TEXT("Low-confidence profile requires review"), Profile.bRequiresReview);

    FUWAxisProfile High;
    High.Confidence = 0.9f;
    High.Source = TEXT("siglip");
    Profile.SetAxis(UWAutoLabelAxes::Taxonomy, High, TEXT("Stage1"));
    Profile.RecomputeReviewFlag(0.4f);
    TestFalse(TEXT("High-confidence profile no longer requires review"), Profile.bRequiresReview);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
