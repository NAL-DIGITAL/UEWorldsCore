// Copyright NALWorlds Team. All Rights Reserved.

#include "Stage2RichVisionTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Stages/UWStage2RichVision.h"
#include "TagProfile/UWTagProfile.h"
#include "Cascade/UWStageContext.h"
#include "Cascade/UWStageStatus.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage2SkeletonTest,
    "UEWorlds.AutoLabel.Stage2.Skeleton",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage2SkeletonTest::RunTest(const FString& /*Parameters*/)
{
    UUWStage2RichVision* Stage = NewObject<UUWStage2RichVision>();
    TestEqual(TEXT("stage id"), Stage->GetStageId(), FName(TEXT("Stage2_RichVision")));
    TestTrue(TEXT("budget reasonable"),
        Stage->GetBudgetMs() >= 1000.f && Stage->GetBudgetMs() <= 5000.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage2SkippedDefaultTest,
    "UEWorlds.AutoLabel.Stage2.SkippedDefault",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage2SkippedDefaultTest::RunTest(const FString& /*Parameters*/)
{
    UUWStage2RichVision* Stage = NewObject<UUWStage2RichVision>();
    FUWTagProfile Profile;
    FUWStageContext Ctx;
    const FUWStageResult R = Stage->Run(Profile, Ctx);
    TestEqual(TEXT("status skipped"), (int32)R.Status, (int32)EUWStageStatus::Skipped);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
