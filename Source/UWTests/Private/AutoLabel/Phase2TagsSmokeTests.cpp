// Copyright NALWorlds Team. All Rights Reserved.

#include "Phase2TagsSmokeTests.h"
#include "GameplayTagsManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWPhase2TagsSmokeTest,
    "UEWorlds.AutoLabel.Tags.Phase2Registered",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWPhase2TagsSmokeTest::RunTest(const FString&)
{
    const TArray<FName> Expected = {
        TEXT("UW.Spatial.Region.Room"),
        TEXT("UW.Spatial.Region.Outdoor"),
        TEXT("UW.Navigation.Cover"),
        TEXT("UW.Navigation.Vantage"),
        TEXT("UW.Navigation.Choke"),
        TEXT("UW.Navigation.DeadEnd"),
        TEXT("UW.Navigation.Loop"),
        TEXT("UW.Lighting.Bright"),
        TEXT("UW.Lighting.Dark"),
        TEXT("UW.Lighting.Switchable"),
        TEXT("UW.Environment.Reverb.Small"),
        TEXT("UW.Environment.Reverb.Medium"),
        TEXT("UW.Environment.Reverb.Large"),
    };
    for (const FName& N : Expected)
    {
        const FGameplayTag T = FGameplayTag::RequestGameplayTag(N, /*ErrorIfNotFound=*/false);
        TestTrue(FString::Printf(TEXT("Tag %s exists"), *N.ToString()), T.IsValid());
    }
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
