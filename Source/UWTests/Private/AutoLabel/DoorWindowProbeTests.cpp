#include "DoorWindowProbeTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Probes/UWDoorWindowProbe.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWDoorProbeThinTallTest,
    "UEWorlds.AutoLabel.Probes.DoorThinTall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWDoorProbeThinTallTest::RunTest(const FString&)
{
    FUWWallFeature W;
    W.Bounds = FBox(FVector(-7,-40,0), FVector(7,40,200));
    W.IsHole = false;
    W.WallAdjacent = true;
    TArray<FUWAffordanceSocket> Out;
    FUWDoorWindowProbe::EvaluateFeatures({W}, Out);
    TestEqual(TEXT("one socket"), Out.Num(), 1);
    if (Out.Num() > 0)
    {
        TestEqual(TEXT("openable tag"),
            Out[0].AffordanceTag.GetTagName(),
            FName(TEXT("UW.Affordance.Openable")));
        TestEqual(TEXT("named Door_0"),
            Out[0].Name, FName(TEXT("Door_0")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWWindowProbeHoleTest,
    "UEWorlds.AutoLabel.Probes.WindowHole",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWWindowProbeHoleTest::RunTest(const FString&)
{
    FUWWallFeature W;
    W.Bounds = FBox(FVector(-2,-60,80), FVector(2,60,160));
    W.IsHole = true;
    W.WallAdjacent = true;
    TArray<FUWAffordanceSocket> Out;
    FUWDoorWindowProbe::EvaluateFeatures({W}, Out);
    TestEqual(TEXT("one socket"), Out.Num(), 1);
    if (Out.Num() > 0)
    {
        TestEqual(TEXT("openable tag"),
            Out[0].AffordanceTag.GetTagName(),
            FName(TEXT("UW.Affordance.Openable")));
        TestEqual(TEXT("named Window_0"),
            Out[0].Name, FName(TEXT("Window_0")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWDoorWindowProbeNonWallRejectedTest,
    "UEWorlds.AutoLabel.Probes.DoorWindowNonWallRejected",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWDoorWindowProbeNonWallRejectedTest::RunTest(const FString&)
{
    FUWWallFeature W;
    W.Bounds = FBox(FVector(-7,-40,0), FVector(7,40,200));
    W.IsHole = false;
    W.WallAdjacent = false;
    TArray<FUWAffordanceSocket> Out;
    FUWDoorWindowProbe::EvaluateFeatures({W}, Out);
    TestEqual(TEXT("rejected"), Out.Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
