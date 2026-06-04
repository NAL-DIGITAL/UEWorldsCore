#include "SpatialClustererTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Scene/UWSpatialClusterer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSpatialClustererTwoClustersTest,
    "UEWorlds.AutoLabel.Scene.SpatialClustererTwoClusters",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSpatialClustererTwoClustersTest::RunTest(const FString&)
{
    TArray<FVector> Pts = {
        FVector(0,0,0), FVector(10,0,0), FVector(0,10,0), FVector(10,10,0),
        FVector(500,500,0), FVector(510,500,0), FVector(500,510,0),
    };
    TArray<int32> Labels;
    const int32 NumClusters = FUWSpatialClusterer::DBSCAN(Pts, 50.f, 2, Labels);
    TestEqual(TEXT("2 clusters"), NumClusters, 2);
    TestEqual(TEXT("label count == points"), Labels.Num(), Pts.Num());
    TestEqual(TEXT("p0 in cluster 0"), Labels[0], 0);
    TestEqual(TEXT("p4 in cluster 1"), Labels[4], 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSpatialClustererNoiseTest,
    "UEWorlds.AutoLabel.Scene.SpatialClustererNoise",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSpatialClustererNoiseTest::RunTest(const FString&)
{
    TArray<FVector> Pts = { FVector(0,0,0), FVector(10000,0,0), FVector(0,10000,0) };
    TArray<int32> Labels;
    FUWSpatialClusterer::DBSCAN(Pts, 50.f, 2, Labels);
    for (int32 L : Labels) { TestEqual(TEXT("noise label = -1"), L, -1); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSpatialClustererEmptyTest,
    "UEWorlds.AutoLabel.Scene.SpatialClustererEmpty",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSpatialClustererEmptyTest::RunTest(const FString&)
{
    TArray<FVector> Pts;
    TArray<int32> Labels;
    const int32 N = FUWSpatialClusterer::DBSCAN(Pts, 50.f, 2, Labels);
    TestEqual(TEXT("0 clusters"), N, 0);
    TestEqual(TEXT("0 labels"), Labels.Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
