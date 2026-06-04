#include "ContainerProbeTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Probes/UWContainerProbe.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWContainerProbeBoxOpenTopTest,
    "UEWorlds.AutoLabel.Probes.ContainerBoxOpenTop",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWContainerProbeBoxOpenTopTest::RunTest(const FString&)
{
    FUWCavity C;
    C.Center = FVector::ZeroVector;
    C.Extent = FVector(40, 40, 30);
    C.HasOpenTop = true;
    TArray<FUWAffordanceSocket> Out;
    FUWContainerProbe::EvaluateCavities({C}, Out);
    TestEqual(TEXT("one socket"), Out.Num(), 1);
    if (Out.Num() > 0)
    {
        TestEqual(TEXT("hideable tag"),
            Out[0].AffordanceTag.GetTagName(),
            FName(TEXT("UW.Affordance.Hideable")));
        TestEqual(TEXT("named Storage_0"),
            Out[0].Name, FName(TEXT("Storage_0")));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWContainerProbeDrawerTest,
    "UEWorlds.AutoLabel.Probes.ContainerDrawer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWContainerProbeDrawerTest::RunTest(const FString&)
{
    FUWCavity C; C.Extent = FVector(40,40,30); C.HasDrawerOpening = true;
    TArray<FUWAffordanceSocket> Out;
    FUWContainerProbe::EvaluateCavities({C}, Out);
    TestEqual(TEXT("one socket"), Out.Num(), 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWContainerProbeClosedRejectedTest,
    "UEWorlds.AutoLabel.Probes.ContainerClosedRejected",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWContainerProbeClosedRejectedTest::RunTest(const FString&)
{
    FUWCavity C; C.Extent = FVector(40,40,30);
    C.HasOpenTop = false; C.HasDrawerOpening = false;
    TArray<FUWAffordanceSocket> Out;
    FUWContainerProbe::EvaluateCavities({C}, Out);
    TestEqual(TEXT("rejected"), Out.Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWContainerProbeTooSmallTest,
    "UEWorlds.AutoLabel.Probes.ContainerTooSmall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWContainerProbeTooSmallTest::RunTest(const FString&)
{
    FUWCavity C; C.Extent = FVector(8,8,8);  // 16x16x16cm volume = 4096cm3 < 8000
    C.HasOpenTop = true;
    TArray<FUWAffordanceSocket> Out;
    FUWContainerProbe::EvaluateCavities({C}, Out);
    TestEqual(TEXT("rejected"), Out.Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
