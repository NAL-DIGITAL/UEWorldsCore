#include "LightingAggregatorTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Scene/UWLightingAggregator.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLightingBrightDarkTest,
    "UEWorlds.AutoLabel.Scene.LightingBrightDark",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWLightingBrightDarkTest::RunTest(const FString&)
{
    TArray<FUWLightSample> Samples = {
        { FVector(0,0,0), 5000.f, true },
        { FVector(100,0,0), 4500.f, false },
        { FVector(1000,1000,0), 50.f, false },
    };
    FUWLightingResult R = FUWLightingAggregator::Aggregate(Samples, 3000.f, 200.f);
    TestEqual(TEXT("2 bright zones"), R.BrightZones.Num(), 2);
    TestEqual(TEXT("1 dark zone"), R.DarkZones.Num(), 1);
    TestEqual(TEXT("1 switchable"), R.SwitchableCount, 1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWLightingEmptyTest,
    "UEWorlds.AutoLabel.Scene.LightingEmpty",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWLightingEmptyTest::RunTest(const FString&)
{
    TArray<FUWLightSample> Empty;
    FUWLightingResult R = FUWLightingAggregator::Aggregate(Empty, 3000.f, 200.f);
    TestEqual(TEXT("no bright"), R.BrightZones.Num(), 0);
    TestEqual(TEXT("no dark"), R.DarkZones.Num(), 0);
    TestEqual(TEXT("no switchable"), R.SwitchableCount, 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
