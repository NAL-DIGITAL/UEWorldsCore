// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Stages/UWStage5BehaviorInference.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

static void SeedMaterial(FUWTagProfile& P, const TCHAR* Tag)
{
    FUWAxisProfile A;
    A.Confidence = 0.9f;
    A.Source = TEXT("rule");
    A.Tags.AddTag(FGameplayTag::RequestGameplayTag(FName(Tag), false));
    P.SetAxis(UWAutoLabelAxes::Material, A, TEXT("Stage0_ZeroCost"));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStage5InfersAudioAndReactions,
    "UEWorlds.AutoLabel.Stage5.InfersAudioAndReactions",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStage5InfersAudioAndReactions::RunTest(const FString& Parameters)
{
    UUWStage5BehaviorInference* Stage = NewObject<UUWStage5BehaviorInference>();
    FUWTagProfile Profile;
    SeedMaterial(Profile, TEXT("UW.Taxonomy.Material.Wood"));
    FUWStageContext Ctx;
    const FUWStageResult R = Stage->Run(Profile, Ctx);
    TestEqual(TEXT("Updated"), R.Status, EUWStageStatus::Updated);

    const FUWAxisProfile* Audio = Profile.FindAxis(UWAutoLabelAxes::AudioSurface);
    TestNotNull(TEXT("Audio axis populated"), Audio);
    if (Audio)
    {
        TestTrue(TEXT("Has Audio.Surface.Wood"),
            Audio->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(
                TEXT("UW.Audio.Surface.Wood"), false)));
    }
    const FUWAxisProfile* React = Profile.FindAxis(UWAutoLabelAxes::Reaction);
    TestNotNull(TEXT("Reaction axis populated"), React);
    if (React)
    {
        TestTrue(TEXT("Has Reaction.Flammable"),
            React->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(
                TEXT("UW.Reaction.Flammable"), false)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStage5NoChangeWithoutMaterial,
    "UEWorlds.AutoLabel.Stage5.NoChangeWithoutMaterial",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStage5NoChangeWithoutMaterial::RunTest(const FString& Parameters)
{
    UUWStage5BehaviorInference* Stage = NewObject<UUWStage5BehaviorInference>();
    FUWTagProfile Profile;
    FUWStageContext Ctx;
    const FUWStageResult R = Stage->Run(Profile, Ctx);
    TestEqual(TEXT("No change"), R.Status, EUWStageStatus::NoChange);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
