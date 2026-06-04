// Copyright NALWorlds Team. All Rights Reserved.

#include "Stage2RichVisionTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Stages/UWStage2RichVision.h"
#include "TagProfile/UWTagProfile.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "Cascade/UWStageContext.h"
#include "Cascade/UWStageStatus.h"
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendContract.h"
#include "Capture/UWCaptureCache.h"
#include "PBR/UWPBRStatistics.h"
#include "Engine/Engine.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage2BackendMergeTest,
    "UEWorlds.AutoLabel.Stage2.BackendMerge",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage2BackendMergeTest::RunTest(const FString& /*Parameters*/)
{
    UUWVisionBackendClient* Client = GEngine->GetEngineSubsystem<UUWVisionBackendClient>();
    TestNotNull(TEXT("backend client subsystem"), Client);
    if (!Client) { return false; }

    // Mock JSON shape matches FUWBackendContract::ParseResponse:
    //  - axes -> { tags:[...], confidence, source }
    //  - provenance -> { model, latency_ms }
    const FString MockJson = TEXT(
        "{"
        "\"axes\":{"
        "\"Function\":{"
        "\"tags\":[\"UW.Taxonomy.Function.LightSource\"],"
        "\"confidence\":0.9,"
        "\"source\":\"molmo2-mock\""
        "}"
        "},"
        "\"provenance\":{"
        "\"model\":\"molmo2-4b-v2-mock\","
        "\"latency_ms\":42"
        "}"
        "}");
    Client->SetMockTransportForTests(MockJson);

    FUWStageContext Ctx;
    Ctx.Captures = MakeShared<FUWCaptureCache>();
    FUWCachedView View; View.Width = 4; View.Height = 4; View.RgbaPixels.SetNumZeroed(64);
    TArray<FUWCachedView> Views; Views.Add(MoveTemp(View));
    Ctx.Captures->Put(TEXT("sha:test"), MoveTemp(Views));

    FGameplayTagContainer Allow;
    const FGameplayTag LightSourceTag = FGameplayTag::RequestGameplayTag(
        TEXT("UW.Taxonomy.Function.LightSource"), false);
    if (LightSourceTag.IsValid())
    {
        Allow.AddTag(LightSourceTag);
    }
    Ctx.AllowedTags.Add(FName(TEXT("Function")), Allow);

    FUWTagProfile Profile;
    Profile.ContentHash = TEXT("sha:test");

    UUWStage2RichVision* Stage = NewObject<UUWStage2RichVision>();
    const FUWStageResult Result = Stage->Run(Profile, Ctx);

    Client->ClearMockTransportForTests();

    TestEqual(TEXT("status updated"),
        (int32)Result.Status, (int32)EUWStageStatus::Updated);

    const FUWAxisProfile* FuncAxis = Profile.FindAxis(FName(TEXT("Function")));
    TestNotNull(TEXT("function axis populated"), FuncAxis);
    if (FuncAxis && LightSourceTag.IsValid())
    {
        TestTrue(TEXT("light source tag present"),
            FuncAxis->Tags.HasTagExact(LightSourceTag));
    }

    const FString* ModelVer = Profile.ModelVersions.Find(FName(TEXT("Stage2_RichVision")));
    TestNotNull(TEXT("model version recorded"), ModelVer);
    if (ModelVer)
    {
        TestEqual(TEXT("model version value"), *ModelVer, FString(TEXT("molmo2-4b-v2-mock")));
    }

    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage2PBRMaterialMergeTest,
    "UEWorlds.AutoLabel.Stage2.PBRMaterialMerge",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage2PBRMaterialMergeTest::RunTest(const FString&)
{
    FUWTagProfile P;
    FUWPBRStatistics MetalStats;
    MetalStats.MetallicMean = 0.9f;
    MetalStats.RoughnessMean = 0.15f;
    UUWStage2RichVision::ApplyPBRStatsToProfile(P, MetalStats);
    const FUWAxisProfile* Mat = P.FindAxis(FName(TEXT("Material")));
    TestNotNull(TEXT("material axis populated"), Mat);
    if (Mat)
    {
        TestTrue(TEXT("metal tag present"),
            Mat->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(
                TEXT("UW.Taxonomy.Material.Metal"), false)));
        TestTrue(TEXT("confidence > 0.6"), Mat->Confidence > 0.6f);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage2PBREmissiveAddsLightSourceTest,
    "UEWorlds.AutoLabel.Stage2.PBREmissiveAddsLightSource",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage2PBREmissiveAddsLightSourceTest::RunTest(const FString&)
{
    FUWTagProfile P;
    FUWPBRStatistics S;
    S.EmissiveMean = 0.8f;
    UUWStage2RichVision::ApplyPBRStatsToProfile(P, S);
    const FUWAxisProfile* Fn = P.FindAxis(FName(TEXT("Function")));
    TestNotNull(TEXT("function axis populated"), Fn);
    if (Fn)
    {
        TestTrue(TEXT("light source"),
            Fn->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(
                TEXT("UW.Taxonomy.Function.LightSource"), false)));
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
