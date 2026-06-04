#include "SceneAnalyzerTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Scene/UWSceneAnalyzer.h"
#include "Backend/UWVisionBackendClient.h"
#include "Backend/UWBackendContract.h"
#include "Engine/Engine.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSceneAnalyzerSkeletonTest,
    "UEWorlds.AutoLabel.Scene.AnalyzerSkeleton",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSceneAnalyzerSkeletonTest::RunTest(const FString&)
{
    UUWSceneAnalyzer* A = NewObject<UUWSceneAnalyzer>();
    TestNotNull(TEXT("instance"), A);
    FUWSceneTags Tags;
    A->AnalyzeWorld(nullptr, Tags);
    TestEqual(TEXT("no spatial regions"), Tags.SpatialRegions.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSceneAnalyzerWiresPositionsTest,
    "UEWorlds.AutoLabel.Scene.AnalyzerWiresPositions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSceneAnalyzerWiresPositionsTest::RunTest(const FString&)
{
    UUWSceneAnalyzer* A = NewObject<UUWSceneAnalyzer>();
    TArray<FVector> Pts = {
        FVector(0,0,0), FVector(50,0,0), FVector(0,50,0),
        FVector(5000,5000,0), FVector(5050,5000,0), FVector(5000,5050,0)
    };
    FUWSceneTags Out;
    A->AnalyzeActorPositions(Pts, /*EpsCm=*/100.f, /*MinPts=*/2, Out);
    TestEqual(TEXT("2 spatial regions"), Out.SpatialRegions.Num(), 2);
    if (Out.SpatialRegions.Num() > 0)
    {
        TestTrue(TEXT("region 0 tagged Room"),
            Out.SpatialRegions[0].Tags.HasTagExact(
                FGameplayTag::RequestGameplayTag(TEXT("UW.Spatial.Region.Room"), false)));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSceneAnalyzerCaptionMergeTest,
    "UEWorlds.AutoLabel.Scene.AnalyzerCaptionMerge",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSceneAnalyzerCaptionMergeTest::RunTest(const FString&)
{
    UUWVisionBackendClient* C = GEngine->GetEngineSubsystem<UUWVisionBackendClient>();
    const FString MockJson = TEXT(
        "{"
        "  \"axes\":{"
        "    \"Spatial\":{"
        "      \"tags\":[\"UW.Spatial.Region.Room\"],"
        "      \"confidence\":0.9,"
        "      \"source\":\"scenegraph-mock\""
        "    }"
        "  },"
        "  \"provenance\":{\"model\":\"scenegraph-mock\",\"latency_ms\":12}"
        "}");
    C->SetMockTransportForTests(MockJson);

    UUWSceneAnalyzer* A = NewObject<UUWSceneAnalyzer>();
    FUWSceneTags T;
    FGameplayTagContainer SpatialAllow;
    SpatialAllow.AddTag(FGameplayTag::RequestGameplayTag(
        TEXT("UW.Spatial.Region.Room"), false));
    TMap<FName, FGameplayTagContainer> Allow;
    Allow.Add(FName(TEXT("Spatial")), SpatialAllow);

    A->RequestRoomCaption(TEXT(""), Allow, T);
    TestTrue(TEXT("region populated"), T.SpatialRegions.Num() > 0);
    if (T.SpatialRegions.Num() > 0)
    {
        TestTrue(TEXT("region tagged Room"),
            T.SpatialRegions[0].Tags.HasTagExact(
                FGameplayTag::RequestGameplayTag(TEXT("UW.Spatial.Region.Room"), false)));
        TestEqual(TEXT("caption matches"),
            T.SpatialRegions[0].Caption, FString(TEXT("UW.Spatial.Region.Room")));
    }
    C->ClearMockTransportForTests();
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
