// Copyright NALWorlds Team. All Rights Reserved.

#include "Phase2IntegrationTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Cascade/UWCascadeOrchestrator.h"
#include "Cascade/UWStageContext.h"
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendContract.h"
#include "TagProfile/UWTagProfile.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "TagProfile/UWTagProfileStore.h"
#include "Capture/UWCaptureCache.h"
#include "UWAutoLabelSettings.h"
#include "GameplayTagContainer.h"
#include "Engine/Engine.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPhase2CascadeChairTest,
    "UEWorlds.AutoLabel.Phase2.CascadeChair",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPhase2CascadeChairTest::RunTest(const FString&)
{
    // Disable share-cache short-circuit so all stages run.
    UUWAutoLabelSettings* M = GetMutableDefault<UUWAutoLabelSettings>();
    const bool bWasShareEnabled = M->bEnableShareCache;
    M->bEnableShareCache = false;

    UUWVisionBackendClient* C = GEngine->GetEngineSubsystem<UUWVisionBackendClient>();
    TestNotNull(TEXT("backend client"), C);
    if (!C) { M->bEnableShareCache = bWasShareEnabled; return false; }

    // One mock response covering Taxonomy + Function + Affordance.
    // Every endpoint (whole-mesh, rich-vision, part-seg) returns the same payload.
    const FString MockJson = TEXT(
        "{"
        "  \"axes\":{"
        "    \"Taxonomy\":{"
        "      \"tags\":[\"UW.Taxonomy.Category.Furniture.Chair\"],"
        "      \"confidence\":0.92,\"source\":\"siglip-mock\"},"
        "    \"Function\":{"
        "      \"tags\":[\"UW.Taxonomy.Function.Sittable\"],"
        "      \"confidence\":0.88,\"source\":\"molmo2-mock\"},"
        "    \"Affordance\":{"
        "      \"tags\":[\"UW.Affordance.Sittable\"],"
        "      \"confidence\":0.82,\"source\":\"sam2-mock\"}"
        "  },"
        "  \"provenance\":{\"model\":\"phase2-mock\",\"latency_ms\":17}"
        "}");
    C->SetMockTransportForTests(MockJson);

    UUWCascadeOrchestrator* O = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
    TestNotNull(TEXT("orchestrator"), O);
    if (!O) {
        C->ClearMockTransportForTests();
        M->bEnableShareCache = bWasShareEnabled;
        return false;
    }

    FUWTagProfile P;
    P.AssetPath = TEXT("/Game/Test/SM_Chair_Wooden_01.SM_Chair_Wooden_01");
    P.ContentHash = TEXT("sha:phase2chair");
    FUWStageContext Ctx;
    Ctx.Captures = MakeShared<FUWCaptureCache>();
    FUWCachedView V; V.Width = 4; V.Height = 4; V.RgbaPixels.SetNumZeroed(64);
    TArray<FUWCachedView> Vs; Vs.Add(MoveTemp(V));
    Ctx.Captures->Put(TEXT("sha:phase2chair"), MoveTemp(Vs));

    // Allowed-tag whitelist for the three axes (schema enforcement).
    FGameplayTagContainer TaxAllow;
    TaxAllow.AddTag(FGameplayTag::RequestGameplayTag(
        TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    Ctx.AllowedTags.Add(UWAutoLabelAxes::Taxonomy, TaxAllow);

    FGameplayTagContainer FnAllow;
    FnAllow.AddTag(FGameplayTag::RequestGameplayTag(
        TEXT("UW.Taxonomy.Function.Sittable"), false));
    Ctx.AllowedTags.Add(UWAutoLabelAxes::Function, FnAllow);

    FGameplayTagContainer AffAllow;
    AffAllow.AddTag(FGameplayTag::RequestGameplayTag(
        TEXT("UW.Affordance.Sittable"), false));
    Ctx.AllowedTags.Add(FName(TEXT("Affordance")), AffAllow);

    // UUWCascadeOrchestrator is an EngineSubsystem - one instance for the whole test
    // process - and UEWorlds.AutoLabel.Orchestrator.* runs earlier in alphabetical order
    // and leaves it holding two fake stages that write only the Taxonomy axis. That is
    // exactly the failure this test showed: taxonomy populated, function and affordance
    // null. Rebuilding the real pipeline here makes the test independent of run order.
    O->RegisterDefaultStages();

    const FUWCascadeRunResult Res = O->RunCascade(P, Ctx);
    TestFalse(TEXT("share cache not used"), Res.bUsedShareCache);
    TestNotNull(TEXT("taxonomy populated"),
        P.FindAxis(UWAutoLabelAxes::Taxonomy));
    TestNotNull(TEXT("function populated"),
        P.FindAxis(UWAutoLabelAxes::Function));
    TestNotNull(TEXT("affordance populated"),
        P.FindAxis(FName(TEXT("Affordance"))));
    TestFalse(TEXT("not flagged for review"), P.bRequiresReview);

    C->ClearMockTransportForTests();
    M->bEnableShareCache = bWasShareEnabled;
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
