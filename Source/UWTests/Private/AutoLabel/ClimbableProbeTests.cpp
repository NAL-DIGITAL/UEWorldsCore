#include "ClimbableProbeTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Probes/UWClimbableProbe.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWClimbableProbeTallVerticalTest,
    "UEWorlds.AutoLabel.Probes.ClimbableTallVertical",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWClimbableProbeTallVerticalTest::RunTest(const FString&)
{
    FUWVerticalFace F;
    F.Center = FVector(0, 0, 100);
    F.Normal = FVector(1, 0, 0);
    F.Height = 200.f; F.Width = 80.f;
    F.LandingTopExists = true;
    TArray<FUWAffordanceSocket> Out;
    FUWClimbableProbe::EvaluateFaces({F}, Out);
    TestEqual(TEXT("one socket"), Out.Num(), 1);
    if (Out.Num() > 0)
    {
        TestEqual(TEXT("climbable tag"),
            Out[0].AffordanceTag.GetTagName(), FName(TEXT("UW.Affordance.Climbable")));
        TestEqual(TEXT("named ClimbStart_0"),
            Out[0].Name, FName(TEXT("ClimbStart_0")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWClimbableProbeNoLandingTest,
    "UEWorlds.AutoLabel.Probes.ClimbableNoLanding",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWClimbableProbeNoLandingTest::RunTest(const FString&)
{
    FUWVerticalFace F;
    F.Center = FVector(0,0,100); F.Normal = FVector(1,0,0);
    F.Height = 200.f; F.Width = 80.f;
    F.LandingTopExists = false;
    TArray<FUWAffordanceSocket> Out;
    FUWClimbableProbe::EvaluateFaces({F}, Out);
    TestEqual(TEXT("rejected"), Out.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWClimbableProbeTooShortTest,
    "UEWorlds.AutoLabel.Probes.ClimbableTooShort",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWClimbableProbeTooShortTest::RunTest(const FString&)
{
    FUWVerticalFace F;
    F.Center = FVector(0,0,50); F.Normal = FVector(1,0,0);
    F.Height = 80.f; F.Width = 80.f;
    F.LandingTopExists = true;
    TArray<FUWAffordanceSocket> Out;
    FUWClimbableProbe::EvaluateFaces({F}, Out);
    TestEqual(TEXT("rejected"), Out.Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
