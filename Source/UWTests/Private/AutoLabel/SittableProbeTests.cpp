#include "SittableProbeTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Probes/UWSittableProbe.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSittableProbeChairSurfaceTest,
    "UEWorlds.AutoLabel.Probes.SittableChairSurface",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSittableProbeChairSurfaceTest::RunTest(const FString&)
{
    FUWHorizontalFace F;
    F.Center = FVector(0, 0, 45);
    F.Normal = FVector(0, 0, 1);
    F.Width = 40.f; F.Depth = 40.f;
    TArray<FUWAffordanceSocket> Sockets;
    FUWSittableProbe::EvaluateFaces({F}, /*FloorZ=*/0.f, Sockets);
    TestEqual(TEXT("one socket"), Sockets.Num(), 1);
    if (Sockets.Num() > 0)
    {
        TestEqual(TEXT("named seat"), Sockets[0].Name, FName(TEXT("Seat_0")));
        TestEqual(TEXT("sittable tag"),
            Sockets[0].AffordanceTag.GetTagName(), FName(TEXT("UW.Affordance.Sittable")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSittableProbeTooLowTest,
    "UEWorlds.AutoLabel.Probes.SittableTooLow",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSittableProbeTooLowTest::RunTest(const FString&)
{
    FUWHorizontalFace F;
    F.Center = FVector(0, 0, 10);
    F.Normal = FVector(0, 0, 1); F.Width = 40.f; F.Depth = 40.f;
    TArray<FUWAffordanceSocket> Out;
    FUWSittableProbe::EvaluateFaces({F}, 0.f, Out);
    TestEqual(TEXT("rejected"), Out.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSittableProbeTooSmallTest,
    "UEWorlds.AutoLabel.Probes.SittableTooSmall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSittableProbeTooSmallTest::RunTest(const FString&)
{
    FUWHorizontalFace F;
    F.Center = FVector(0, 0, 45);
    F.Normal = FVector(0, 0, 1); F.Width = 20.f; F.Depth = 20.f;
    TArray<FUWAffordanceSocket> Out;
    FUWSittableProbe::EvaluateFaces({F}, 0.f, Out);
    TestEqual(TEXT("rejected"), Out.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWSittableProbeWrongNormalTest,
    "UEWorlds.AutoLabel.Probes.SittableWrongNormal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWSittableProbeWrongNormalTest::RunTest(const FString&)
{
    FUWHorizontalFace F;
    F.Center = FVector(0, 0, 45);
    F.Normal = FVector(1, 0, 0);  // sideways
    F.Width = 40.f; F.Depth = 40.f;
    TArray<FUWAffordanceSocket> Out;
    FUWSittableProbe::EvaluateFaces({F}, 0.f, Out);
    TestEqual(TEXT("rejected"), Out.Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
