// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Stages/UWStage1WholeMeshVision.h"
#include "Backend/UWVisionBackendClient.h"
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

#endif // WITH_DEV_AUTOMATION_TESTS
