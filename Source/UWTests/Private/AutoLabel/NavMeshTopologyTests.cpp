#include "NavMeshTopologyTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Scene/UWNavMeshTopology.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWNavMeshTopologyDeadEndTest,
    "UEWorlds.AutoLabel.Scene.NavTopologyDeadEnd",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWNavMeshTopologyDeadEndTest::RunTest(const FString&)
{
    // Linear graph A-B-C.
    FUWNavGraph G;
    G.NodePositions = { FVector(0,0,0), FVector(100,0,0), FVector(200,0,0) };
    G.Edges = { {0,1}, {1,2} };
    FUWNavTopologyResult R = FUWNavMeshTopology::Classify(G);
    TestEqual(TEXT("2 dead-ends (endpoints)"), R.DeadEndNodes.Num(), 2);
    TestEqual(TEXT("no chokes for line graph"), R.ChokeNodes.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWNavMeshTopologyChokeTest,
    "UEWorlds.AutoLabel.Scene.NavTopologyChoke",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWNavMeshTopologyChokeTest::RunTest(const FString&)
{
    // Two triangles joined by bridge through node 3.
    FUWNavGraph G;
    G.NodePositions = {
        FVector(0,0,0), FVector(50,0,0), FVector(100,0,0),
        FVector(150,0,0),
        FVector(200,0,0), FVector(250,0,0), FVector(300,0,0) };
    G.Edges = {
        {0,1},{1,2},{2,0},
        {2,3},
        {3,4},
        {4,5},{5,6},{6,4} };
    FUWNavTopologyResult R = FUWNavMeshTopology::Classify(G);
    TestTrue(TEXT("node 3 marked choke"), R.ChokeNodes.Contains(3));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWNavMeshTopologyEmptyTest,
    "UEWorlds.AutoLabel.Scene.NavTopologyEmpty",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWNavMeshTopologyEmptyTest::RunTest(const FString&)
{
    FUWNavGraph G;
    FUWNavTopologyResult R = FUWNavMeshTopology::Classify(G);
    TestEqual(TEXT("no dead-ends"), R.DeadEndNodes.Num(), 0);
    TestEqual(TEXT("no chokes"), R.ChokeNodes.Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
