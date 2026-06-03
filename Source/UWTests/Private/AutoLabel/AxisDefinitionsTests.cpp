// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "TagProfile/UWAxisDefinitions.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelAxisDefinitionsExist,
    "UEWorlds.AutoLabel.Axis.Definitions",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelAxisDefinitionsExist::RunTest(const FString& Parameters)
{
    using namespace UWAutoLabelAxes;

    TestFalse(TEXT("Taxonomy axis is non-empty"), Taxonomy.IsNone());
    TestFalse(TEXT("Material axis is non-empty"), Material.IsNone());
    TestFalse(TEXT("Function axis is non-empty"), Function.IsNone());
    TestFalse(TEXT("Affordance axis is non-empty"), Affordance.IsNone());
    TestFalse(TEXT("Physics axis is non-empty"), Physics.IsNone());
    TestFalse(TEXT("AudioSurface axis is non-empty"), AudioSurface.IsNone());
    TestFalse(TEXT("Spatial axis is non-empty"), Spatial.IsNone());
    TestFalse(TEXT("Reaction axis is non-empty"), Reaction.IsNone());
    TestFalse(TEXT("Hazard axis is non-empty"), Hazard.IsNone());

    TestEqual(TEXT("Default-threshold map covers all axes"),
        GetDefaultGateThresholds().Num(), 9);

    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
