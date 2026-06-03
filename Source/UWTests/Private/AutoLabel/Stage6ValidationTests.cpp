// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Stages/UWStage6Validation.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStage6FlagsReviewWhenLow,
    "UEWorlds.AutoLabel.Stage6.FlagsReviewWhenLow",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStage6FlagsReviewWhenLow::RunTest(const FString& Parameters)
{
    UUWStage6Validation* Stage = NewObject<UUWStage6Validation>();
    FUWTagProfile Profile;
    FUWAxisProfile A;
    A.Confidence = 0.2f;
    A.Source = TEXT("rule");
    A.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    Profile.SetAxis(UWAutoLabelAxes::Taxonomy, A, TEXT("Stage0_ZeroCost"));
    FUWStageContext Ctx;
    Stage->Run(Profile, Ctx);
    TestTrue(TEXT("Marked review"), Profile.bRequiresReview);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStage6RemovesConflictingReactionGlass,
    "UEWorlds.AutoLabel.Stage6.RemovesConflictingReactionGlass",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStage6RemovesConflictingReactionGlass::RunTest(const FString& Parameters)
{
    UUWStage6Validation* Stage = NewObject<UUWStage6Validation>();
    FUWTagProfile Profile;

    FUWAxisProfile Mat;
    Mat.Confidence = 0.9f;
    Mat.Source = TEXT("rule");
    Mat.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Glass"), false));
    Profile.SetAxis(UWAutoLabelAxes::Material, Mat, TEXT("Stage0_ZeroCost"));

    FUWAxisProfile React;
    React.Confidence = 0.6f;
    React.Source = TEXT("heuristic");
    React.Tags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Reaction.Flammable"), false));
    Profile.SetAxis(UWAutoLabelAxes::Reaction, React, TEXT("Stage5_BehaviorInference"));

    FUWStageContext Ctx;
    Stage->Run(Profile, Ctx);

    const FUWAxisProfile* Got = Profile.FindAxis(UWAutoLabelAxes::Reaction);
    TestNotNull(TEXT("Reaction axis still present"), Got);
    if (Got)
    {
        TestFalse(TEXT("Flammable removed (conflicts with glass)"),
            Got->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(TEXT("UW.Reaction.Flammable"), false)));
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
