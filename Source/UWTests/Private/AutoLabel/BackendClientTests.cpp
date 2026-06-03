// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Engine/Engine.h"
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendEndpoints.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelBackendClientBuildUrl,
    "UEWorlds.AutoLabel.BackendClient.BuildUrl",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelBackendClientBuildUrl::RunTest(const FString& Parameters)
{
    UUWVisionBackendClient* Client = GEngine->GetEngineSubsystem<UUWVisionBackendClient>();
    TestNotNull(TEXT("Client subsystem exists"), Client);
    if (!Client) return false;
    const FString Url = Client->ResolveUrl(UWAutoLabelEndpoints::WholeMesh);
    TestTrue(TEXT("URL contains base"), Url.StartsWith(TEXT("http")));
    TestTrue(TEXT("URL ends with whole-mesh"), Url.EndsWith(UWAutoLabelEndpoints::WholeMesh));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelBackendClientCallReceivesMockResponse,
    "UEWorlds.AutoLabel.BackendClient.CallReceivesMockResponse",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelBackendClientCallReceivesMockResponse::RunTest(const FString& Parameters)
{
    UUWVisionBackendClient* Client = GEngine->GetEngineSubsystem<UUWVisionBackendClient>();
    if (!Client) return false;

    // Install a mock transport: returns a canned JSON body without hitting network.
    const FString MockBody = TEXT(R"(
    {
      "axes": {
        "Taxonomy": {
          "tags": ["UW.Taxonomy.Category.Furniture.Chair"],
          "confidence": 0.92,
          "source": "siglip"
        }
      },
      "provenance": { "model": "siglip-test", "latency_ms": 5 }
    })");
    Client->SetMockTransportForTests(MockBody);

    FUWLabelRequest Req;
    Req.ImageBase64 = TEXT("AAAA");
    FGameplayTagContainer ChairOnly;
    ChairOnly.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
    Req.AllowedTags.Add(UWAutoLabelAxes::Taxonomy, ChairOnly);

    bool bDone = false;
    FUWLabelResponse Resp;
    Client->CallEndpoint(UWAutoLabelEndpoints::WholeMesh, Req,
        FUWBackendCallback::CreateLambda(
            [&bDone, &Resp](const FUWLabelResponse& R, bool bOk, const FString&)
            {
                if (bOk) { Resp = R; }
                bDone = true;
            }));
    TestTrue(TEXT("Mock callback fired synchronously"), bDone);
    TestEqual(TEXT("Model version"), Resp.ModelVersion, FString(TEXT("siglip-test")));
    const FUWLabelAxisResult* Got = Resp.Axes.Find(UWAutoLabelAxes::Taxonomy);
    TestNotNull(TEXT("Taxonomy axis"), Got);

    Client->ClearMockTransportForTests();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
