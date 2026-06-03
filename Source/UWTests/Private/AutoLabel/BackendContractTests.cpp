// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Backend/UWBackendContract.h"
#include "Backend/UWBackendEndpoints.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelEndpointConstants,
    "UEWorlds.AutoLabel.Backend.EndpointConstants",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelEndpointConstants::RunTest(const FString& Parameters)
{
    using namespace UWAutoLabelEndpoints;
    TestEqual(TEXT("whole-mesh path"), WholeMesh, FString(TEXT("/v1/label/whole-mesh")));
    TestEqual(TEXT("rich-vision path"), RichVision, FString(TEXT("/v1/label/rich-vision")));
    TestEqual(TEXT("part-seg path"), PartSeg, FString(TEXT("/v1/label/part-seg")));
    TestEqual(TEXT("scene-graph path"), SceneGraph, FString(TEXT("/v1/label/scene-graph")));
    TestEqual(TEXT("material-pbr path"), MaterialPbr, FString(TEXT("/v1/label/material-pbr")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelRequestSerialises,
    "UEWorlds.AutoLabel.Backend.RequestSerialises",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelRequestSerialises::RunTest(const FString& Parameters)
{
    FUWLabelRequest Req;
    Req.ImageBase64 = TEXT("dGVzdA==");
    Req.Views = { TEXT("front") };
    Req.AssetHash = TEXT("sha256:abc");
    FGameplayTagContainer ChairOnly;
    ChairOnly.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    Req.AllowedTags.Add(UWAutoLabelAxes::Taxonomy, ChairOnly);
    Req.MinConfidence = 0.5f;
    Req.MaxTagsPerAxis = 3;
    Req.TimeoutMs = 5000;

    const FString Json = FUWBackendContract::SerializeRequest(Req);
    TestTrue(TEXT("Contains image_b64"), Json.Contains(TEXT("\"image_b64\":\"dGVzdA==\"")));
    TestTrue(TEXT("Contains allowed_tags Taxonomy key"), Json.Contains(TEXT("\"Taxonomy\"")));
    TestTrue(TEXT("Contains stage_config"), Json.Contains(TEXT("\"stage_config\"")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelResponseParses,
    "UEWorlds.AutoLabel.Backend.ResponseParses",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelResponseParses::RunTest(const FString& Parameters)
{
    const FString Body = TEXT(R"(
    {
      "axes": {
        "Taxonomy": {
          "tags": ["UW.Taxonomy.Category.Furniture.Chair"],
          "confidence": 0.87,
          "source": "molmo2-4b-v2"
        }
      },
      "provenance": { "model": "molmo2-4b-v2", "latency_ms": 850 }
    })");
    FUWLabelResponse Resp;
    FString Error;
    const bool bOk = FUWBackendContract::ParseResponse(Body, Resp, Error);
    TestTrue(TEXT("Parsed OK"), bOk);
    TestEqual(TEXT("One axis"), Resp.Axes.Num(), 1);
    const FUWLabelAxisResult* Tx = Resp.Axes.Find(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Taxonomy axis present"), Tx);
    if (Tx)
    {
        TestEqual(TEXT("Confidence"), Tx->Confidence, 0.87f);
        TestEqual(TEXT("Source"), Tx->Source, FString(TEXT("molmo2-4b-v2")));
        TestEqual(TEXT("Tags count"), Tx->TagNames.Num(), 1);
    }
    TestEqual(TEXT("Model version"), Resp.ModelVersion, FString(TEXT("molmo2-4b-v2")));
    TestEqual(TEXT("Latency"), Resp.LatencyMs, 850.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelResponseRejectsOutOfSchemaTags,
    "UEWorlds.AutoLabel.Backend.ResponseRejectsOutOfSchemaTags",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelResponseRejectsOutOfSchemaTags::RunTest(const FString& Parameters)
{
    const FString Body = TEXT(R"(
    {
      "axes": {
        "Taxonomy": {
          "tags": ["UW.Taxonomy.Category.Furniture.Chair", "UW.Made.Up.Tag"],
          "confidence": 0.8,
          "source": "test"
        }
      },
      "provenance": { "model": "test", "latency_ms": 1 }
    })");
    FUWLabelResponse Resp;
    FString Error;
    FUWBackendContract::ParseResponse(Body, Resp, Error);

    FGameplayTagContainer Allowed;
    Allowed.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    TMap<FName, FGameplayTagContainer> AllowedMap;
    AllowedMap.Add(UWAutoLabelAxes::Taxonomy, Allowed);
    int32 Violations = 0;
    FUWBackendContract::EnforceSchema(Resp, AllowedMap, Violations);

    const FUWLabelAxisResult* Tx = Resp.Axes.Find(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Axis still exists"), Tx);
    if (Tx)
    {
        TestEqual(TEXT("Only allowed tag remains"), Tx->TagNames.Num(), 1);
        TestEqual(TEXT("Kept the allowed tag"),
            Tx->TagNames[0], FString(TEXT("UW.Taxonomy.Category.Furniture.Chair")));
    }
    TestEqual(TEXT("One violation logged"), Violations, 1);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
