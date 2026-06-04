// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Cascade/UWCascadeOrchestrator.h"
#include "Capture/UWCaptureCache.h"
#include "Backend/UWVisionBackendClient.h"
#include "TagProfile/UWAxisDefinitions.h"
#include "TagProfile/UWTagProfileStore.h"
#include "UWAutoLabelSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelCascadeIntegrationStage0Stage5Stage6,
    "UEWorlds.AutoLabel.Cascade.Integration",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelCascadeIntegrationStage0Stage5Stage6::RunTest(const FString& Parameters)
{
    UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
    if (!Orch) return false;

    UUWVisionBackendClient* Client = GEngine->GetEngineSubsystem<UUWVisionBackendClient>();
    if (Client) Client->SetMockTransportForTests(TEXT(R"(
    {
      "axes": {
        "Taxonomy": {
          "tags": ["UW.Taxonomy.Category.Furniture.Chair"],
          "confidence": 0.95,
          "source": "siglip"
        }
      },
      "provenance": { "model": "siglip-test", "latency_ms": 5 }
    })"));

    FUWTagProfile Profile;
    Profile.AssetPath = TEXT("/Game/Furniture/SM_Chair_Wooden_01.SM_Chair_Wooden_01");
    Profile.SchemaVersion = 1;

    FUWStageContext Ctx;
    Ctx.GateThresholds = UWAutoLabelAxes::GetDefaultGateThresholds();

    FGameplayTagContainer AllowedTax;
    AllowedTax.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    Ctx.AllowedTags.Add(UWAutoLabelAxes::Taxonomy, AllowedTax);
    FGameplayTagContainer AllowedMat;
    AllowedMat.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Wood"), false));
    Ctx.AllowedTags.Add(UWAutoLabelAxes::Material, AllowedMat);

    Orch->RunCascade(Profile, Ctx);

    const FUWAxisProfile* Tax = Profile.FindAxis(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Taxonomy filled"), Tax);
    if (Tax) { TestTrue(TEXT("Confidence at least Stage 0 rule level"), Tax->Confidence >= 0.6f); }
    const FUWAxisProfile* Audio = Profile.FindAxis(UWAutoLabelAxes::AudioSurface);
    TestNotNull(TEXT("Stage5 added audio surface"), Audio);
    if (Audio)
    {
        TestTrue(TEXT("Wood -> Audio.Surface.Wood"),
            Audio->Tags.HasTagExact(FGameplayTag::RequestGameplayTag(TEXT("UW.Audio.Surface.Wood"), false)));
    }
    TestFalse(TEXT("Review flag clear"), Profile.bRequiresReview);

    if (Client) Client->ClearMockTransportForTests();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage2RegisteredTest,
    "UEWorlds.AutoLabel.Cascade.Stage2Registered",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FUWStage2RegisteredTest::RunTest(const FString& Parameters)
{
    UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
    TestNotNull(TEXT("orchestrator"), Orch);
    if (!Orch) return false;
    TestTrue(TEXT("Stage 2 in registry"),
        Orch->IsStageRegistered(FName(TEXT("Stage2_RichVision"))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage3RegisteredTest,
    "UEWorlds.AutoLabel.Cascade.Stage3Registered",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage3RegisteredTest::RunTest(const FString& Parameters)
{
    UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
    TestNotNull(TEXT("orchestrator"), Orch);
    if (!Orch) return false;
    TestTrue(TEXT("Stage 3 in registry"),
        Orch->IsStageRegistered(FName(TEXT("Stage3_PartLevel"))));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWCascadeShareCacheShortCircuitTest,
    "UEWorlds.AutoLabel.Cascade.ShareCacheShortCircuit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWCascadeShareCacheShortCircuitTest::RunTest(const FString& Parameters)
{
    UUWTagProfileStore* Store = GEngine->GetEngineSubsystem<UUWTagProfileStore>();
    UUWCascadeOrchestrator* Orch = GEngine->GetEngineSubsystem<UUWCascadeOrchestrator>();
    TestNotNull(TEXT("share-cache store"), Store);
    TestNotNull(TEXT("orchestrator"), Orch);
    if (!Store || !Orch) return false;

    UUWAutoLabelSettings* Mut = GetMutableDefault<UUWAutoLabelSettings>();
    const bool bWasEnabled = Mut->bEnableShareCache;
    Mut->bEnableShareCache = true;

    Store->SetMockShareCacheTransportForTests(
        FUWShareCacheTransport::CreateLambda(
            [](const FString& Hash, FUWTagProfile& Out, bool& bFound)
            {
                Out.ContentHash = Hash;
                FUWAxisProfile A;
                A.Source = FName(TEXT("share-cache"));
                A.Confidence = 1.f;
                A.Tags.AddTag(FGameplayTag::RequestGameplayTag(
                    TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
                Out.SetAxis(UWAutoLabelAxes::Taxonomy, A, FName(TEXT("ShareCache")));
                bFound = true;
            }));

    FUWTagProfile Profile;
    Profile.ContentHash = TEXT("sha:cached-chair");

    FUWStageContext Ctx;
    Ctx.Captures = MakeShared<FUWCaptureCache>();

    const FUWCascadeRunResult Res = Orch->RunCascade(Profile, Ctx);
    TestTrue(TEXT("share-cache hit recorded"), Res.bUsedShareCache);
    TestEqual(TEXT("no stages ran on short-circuit"), Res.StageResults.Num(), 0);
    TestNotNull(TEXT("taxonomy populated from cache"),
        Profile.FindAxis(UWAutoLabelAxes::Taxonomy));
    TestEqual(TEXT("content hash preserved"),
        Profile.ContentHash, FString(TEXT("sha:cached-chair")));

    Store->ClearMockShareCacheTransportForTests();
    Mut->bEnableShareCache = bWasEnabled;
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
