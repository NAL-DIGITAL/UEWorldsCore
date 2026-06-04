#include "ReverbZoneFitterTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Scene/UWReverbZoneFitter.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWReverbSmallRoomTest,
    "UEWorlds.AutoLabel.Scene.ReverbSmallRoom",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWReverbSmallRoomTest::RunTest(const FString&)
{
    // 3 m × 3 m × 2.5 m = 22.5 m^3 → Small
    FBox Room(FVector(0,0,0), FVector(300,300,250));
    TestEqual(TEXT("small"),
        FUWReverbZoneFitter::ClassifyZoneSize(Room), FName(TEXT("Small")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWReverbMediumHallTest,
    "UEWorlds.AutoLabel.Scene.ReverbMediumHall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWReverbMediumHallTest::RunTest(const FString&)
{
    // 10 × 10 × 4 = 400 m^3 → Medium
    FBox Hall(FVector(0,0,0), FVector(1000,1000,400));
    TestEqual(TEXT("medium"),
        FUWReverbZoneFitter::ClassifyZoneSize(Hall), FName(TEXT("Medium")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWReverbLargeHallTest,
    "UEWorlds.AutoLabel.Scene.ReverbLargeHall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWReverbLargeHallTest::RunTest(const FString&)
{
    // 25 × 25 × 8 = 5000 m^3 → Large
    FBox Hall(FVector(0,0,0), FVector(2500,2500,800));
    TestEqual(TEXT("large"),
        FUWReverbZoneFitter::ClassifyZoneSize(Hall), FName(TEXT("Large")));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
