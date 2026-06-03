// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/StaticMesh.h"
#include "Stages/UWStage0ZeroCost.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStage0NameHeuristic,
    "UEWorlds.AutoLabel.Stage0.NameHeuristic",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStage0NameHeuristic::RunTest(const FString& Parameters)
{
    UUWStage0ZeroCost* Stage = NewObject<UUWStage0ZeroCost>();
    FUWTagProfile Profile;
    Profile.AssetPath = TEXT("/Game/Furniture/SM_Chair_Wooden_01.SM_Chair_Wooden_01");
    FUWStageContext Ctx;
    const FUWStageResult R = Stage->Run(Profile, Ctx);
    TestEqual(TEXT("Status updated"), R.Status, EUWStageStatus::Updated);
    const FUWAxisProfile* Tax = Profile.FindAxis(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Taxonomy axis populated"), Tax);
    if (Tax)
    {
        TestTrue(TEXT("Chair tag inferred"),
            Tax->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(
                TEXT("UW.Taxonomy.Category.Furniture.Chair"), false)));
        TestTrue(TEXT("Confidence positive but below high gate"), Tax->Confidence > 0.f && Tax->Confidence < 0.85f);
        TestEqual(TEXT("Source is rule"), Tax->Source, FName(TEXT("rule")));
    }
    const FUWAxisProfile* Mat = Profile.FindAxis(UWAutoLabelAxes::Material);
    TestNotNull(TEXT("Material axis populated from name keyword"), Mat);
    if (Mat)
    {
        TestTrue(TEXT("Wood material tag"),
            Mat->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(
                TEXT("UW.Taxonomy.Material.Wood"), false)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStage0PathPrior,
    "UEWorlds.AutoLabel.Stage0.PathPrior",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStage0PathPrior::RunTest(const FString& Parameters)
{
    UUWStage0ZeroCost* Stage = NewObject<UUWStage0ZeroCost>();
    FUWTagProfile Profile;
    Profile.AssetPath = TEXT("/Game/Foliage/Trees/SM_Pine_01.SM_Pine_01");
    FUWStageContext Ctx;
    Stage->Run(Profile, Ctx);
    const FUWAxisProfile* Tax = Profile.FindAxis(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Taxonomy populated"), Tax);
    if (Tax)
    {
        TestTrue(TEXT("Vegetation prior fired"),
            Tax->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(
                TEXT("UW.Taxonomy.Category.Natural.Vegetation.Tree"), false)));
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
