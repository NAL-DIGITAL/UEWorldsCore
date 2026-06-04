#include "SceneAnalyzerTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Scene/UWSceneAnalyzer.h"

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

#endif // WITH_DEV_AUTOMATION_TESTS
