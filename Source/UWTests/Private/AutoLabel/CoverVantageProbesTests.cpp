#include "CoverVantageProbesTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Scene/UWCoverVantageProbes.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWCoverProbeTallObstacleTest,
    "UEWorlds.AutoLabel.Scene.CoverProbeTallObstacle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWCoverProbeTallObstacleTest::RunTest(const FString&)
{
    FUWCoverCandidate C;
    C.SurfaceHeightCm = 90.f; C.SurfaceWidthCm = 80.f;
    C.HasLineOfSightToNeighbor = true;
    TestTrue(TEXT("tall enough + LOS"), FUWCoverVantageProbes::IsCover(C));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWCoverProbeTooShortTest,
    "UEWorlds.AutoLabel.Scene.CoverProbeTooShort",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWCoverProbeTooShortTest::RunTest(const FString&)
{
    FUWCoverCandidate C;
    C.SurfaceHeightCm = 40.f; C.SurfaceWidthCm = 80.f;
    C.HasLineOfSightToNeighbor = true;
    TestFalse(TEXT("rejected (too short)"), FUWCoverVantageProbes::IsCover(C));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWCoverProbeNoLOSTest,
    "UEWorlds.AutoLabel.Scene.CoverProbeNoLOS",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWCoverProbeNoLOSTest::RunTest(const FString&)
{
    FUWCoverCandidate C;
    C.SurfaceHeightCm = 90.f; C.SurfaceWidthCm = 80.f;
    C.HasLineOfSightToNeighbor = false;
    TestFalse(TEXT("rejected (no LOS)"), FUWCoverVantageProbes::IsCover(C));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWVantageProbeHighGroundTest,
    "UEWorlds.AutoLabel.Scene.VantageProbeHighGround",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWVantageProbeHighGroundTest::RunTest(const FString&)
{
    FUWVantageCandidate V;
    V.HeightAboveMedianCm = 200.f;
    V.LOSCoverageRatio = 0.8f;
    TestTrue(TEXT("high LOS coverage"), FUWCoverVantageProbes::IsVantage(V));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWVantageProbeLowGroundRejectedTest,
    "UEWorlds.AutoLabel.Scene.VantageProbeLowRejected",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWVantageProbeLowGroundRejectedTest::RunTest(const FString&)
{
    FUWVantageCandidate V;
    V.HeightAboveMedianCm = 50.f; V.LOSCoverageRatio = 0.2f;
    TestFalse(TEXT("rejected"), FUWCoverVantageProbes::IsVantage(V));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
