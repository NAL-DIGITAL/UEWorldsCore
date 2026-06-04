// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Stages/UWStage1WholeMeshVision.h"
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendContract.h"
#include "Capture/UWCaptureCache.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStage1MergesAxisFromMockBackend,
    "UEWorlds.AutoLabel.Stage1.MergesAxisFromMockBackend",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStage1MergesAxisFromMockBackend::RunTest(const FString& Parameters)
{
    UUWVisionBackendClient* Client = GEngine->GetEngineSubsystem<UUWVisionBackendClient>();
    if (!Client) return false;
    Client->SetMockTransportForTests(TEXT(R"(
    {
      "axes": {
        "Taxonomy": {
          "tags": ["UW.Taxonomy.Category.Furniture.Chair"],
          "confidence": 0.92,
          "source": "siglip"
        },
        "Material": {
          "tags": ["UW.Taxonomy.Material.Wood"],
          "confidence": 0.55,
          "source": "siglip"
        }
      },
      "provenance": { "model": "siglip-test", "latency_ms": 5 }
    })"));

    UUWStage1WholeMeshVision* Stage = NewObject<UUWStage1WholeMeshVision>();
    Stage->bForceRemote = true;
    FUWTagProfile Profile;
    Profile.AssetPath = TEXT("/Game/Mesh.Mesh");
    FUWStageContext Ctx;
    FGameplayTagContainer AllowedTax;
    AllowedTax.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    Ctx.AllowedTags.Add(UWAutoLabelAxes::Taxonomy, AllowedTax);
    FGameplayTagContainer AllowedMat;
    AllowedMat.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Material.Wood"), false));
    Ctx.AllowedTags.Add(UWAutoLabelAxes::Material, AllowedMat);

    Stage->Run(Profile, Ctx);
    const FUWAxisProfile* Tax = Profile.FindAxis(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Taxonomy populated"), Tax);
    if (Tax)
    {
        TestEqual(TEXT("Confidence from backend"), Tax->Confidence, 0.92f);
        TestEqual(TEXT("Source preserved"), Tax->Source, FName(TEXT("siglip")));
    }
    const FUWAxisProfile* Mat = Profile.FindAxis(UWAutoLabelAxes::Material);
    TestNotNull(TEXT("Material populated"), Mat);

    TestEqual(TEXT("Model version recorded"),
        Profile.ModelVersions.FindRef(TEXT("Stage1_WholeMeshVision")),
        FString(TEXT("siglip-test")));

    Client->ClearMockTransportForTests();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelStage1LocalCLIPSkippedWithoutMesh,
    "UEWorlds.AutoLabel.Stage1.LocalCLIPSkippedWithoutMesh",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelStage1LocalCLIPSkippedWithoutMesh::RunTest(const FString& Parameters)
{
    UUWStage1WholeMeshVision* Stage = NewObject<UUWStage1WholeMeshVision>();
    Stage->bForceRemote = false;
    FUWTagProfile Profile;
    FUWStageContext Ctx;
    const FUWStageResult R = Stage->Run(Profile, Ctx);
    TestEqual(TEXT("No mesh + local mode -> Skipped"), R.Status, EUWStageStatus::Skipped);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWStage1RealCaptureFlow,
    "UEWorlds.AutoLabel.Stage1.RealCaptureBase64",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWStage1RealCaptureFlow::RunTest(const FString&)
{
    UUWVisionBackendClient* C = GEngine ? GEngine->GetEngineSubsystem<UUWVisionBackendClient>() : nullptr;
    TestNotNull(TEXT("backend client"), C);
    if (!C) return false;

    // Mock backend response (Stage 1 only needs a valid axes object).
    C->SetMockTransportForTests(TEXT(R"(
    {
      "axes": {
        "Taxonomy": {
          "tags": ["UW.Taxonomy.Category.Furniture.Chair"],
          "confidence": 0.9,
          "source": "siglip-mock"
        }
      },
      "provenance": { "model": "siglip-mock", "latency_ms": 1 }
    })"));

    // Capture the request so we can inspect the base64 payload.
    FString CapturedB64;
    C->SetMockRequestInspectorForTests(
        FUWBackendRequestInspector::CreateLambda(
            [&CapturedB64](const FUWLabelRequest& Req)
            {
                CapturedB64 = Req.ImageBase64;
            }));

    // Build a context with a 4x4 RGBA view in the shared cache.
    FUWStageContext Ctx;
    Ctx.Captures = MakeShared<FUWCaptureCache>();
    FUWCachedView V;
    V.Width = 4;
    V.Height = 4;
    V.Azimuth = 0.f;
    V.Elevation = 0.f;
    V.RgbaPixels.SetNumZeroed(4 * 4 * 4);
    // Paint pixels solid red so JPEG has real content (not all-zero alpha).
    for (int32 i = 0; i < V.RgbaPixels.Num(); i += 4)
    {
        V.RgbaPixels[i + 0] = 255;
        V.RgbaPixels[i + 1] = 0;
        V.RgbaPixels[i + 2] = 0;
        V.RgbaPixels[i + 3] = 255;
    }
    FGameplayTagContainer AllowedTax;
    AllowedTax.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    Ctx.AllowedTags.Add(UWAutoLabelAxes::Taxonomy, AllowedTax);

    TArray<FUWCachedView> Vs;
    Vs.Add(MoveTemp(V));
    Ctx.Captures->Put(TEXT("sha:test"), MoveTemp(Vs));

    FUWTagProfile P;
    P.ContentHash = TEXT("sha:test");
    UUWStage1WholeMeshVision* S = NewObject<UUWStage1WholeMeshVision>();
    S->bForceRemote = true;
    const FUWStageResult R = S->Run(P, Ctx);

    TestEqual(TEXT("status"), (int32)R.Status, (int32)EUWStageStatus::Updated);
    TestTrue(TEXT("base64 was populated"), !CapturedB64.IsEmpty());
    TestTrue(TEXT("base64 looks like JPEG"), CapturedB64.StartsWith(TEXT("/9j/")));

    C->ClearMockTransportForTests();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
