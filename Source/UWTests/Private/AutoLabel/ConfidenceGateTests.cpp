// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Cascade/UWConfidenceGate.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGateNeedsAdvanceWhenBelowThreshold,
    "UEWorlds.AutoLabel.Gate.NeedsAdvanceBelowThreshold",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelGateNeedsAdvanceWhenBelowThreshold::RunTest(const FString& Parameters)
{
    FUWTagProfile Profile;
    FUWAxisProfile Axis;
    Axis.Confidence = 0.5f;
    Axis.Source = TEXT("rule");
    Profile.SetAxis(UWAutoLabelAxes::Taxonomy, Axis, TEXT("Stage0"));
    const TMap<FName, float> Thresholds = { { UWAutoLabelAxes::Taxonomy, 0.85f } };
    TestTrue(TEXT("Below threshold => needs advance"),
        FUWConfidenceGate::NeedsAdvance(Profile, UWAutoLabelAxes::Taxonomy, Thresholds));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGateStopsAtThreshold,
    "UEWorlds.AutoLabel.Gate.StopsAtThreshold",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelGateStopsAtThreshold::RunTest(const FString& Parameters)
{
    FUWTagProfile Profile;
    FUWAxisProfile Axis;
    Axis.Confidence = 0.9f;
    Axis.Source = TEXT("siglip");
    Profile.SetAxis(UWAutoLabelAxes::Taxonomy, Axis, TEXT("Stage1"));
    const TMap<FName, float> Thresholds = { { UWAutoLabelAxes::Taxonomy, 0.85f } };
    TestFalse(TEXT("At/above threshold => no advance"),
        FUWConfidenceGate::NeedsAdvance(Profile, UWAutoLabelAxes::Taxonomy, Thresholds));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelGateMissingAxisCountsAsNeedsAdvance,
    "UEWorlds.AutoLabel.Gate.MissingAxisNeedsAdvance",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelGateMissingAxisCountsAsNeedsAdvance::RunTest(const FString& Parameters)
{
    FUWTagProfile Profile;
    const TMap<FName, float> Thresholds = { { UWAutoLabelAxes::Function, 0.8f } };
    TestTrue(TEXT("Missing axis => needs advance"),
        FUWConfidenceGate::NeedsAdvance(Profile, UWAutoLabelAxes::Function, Thresholds));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
