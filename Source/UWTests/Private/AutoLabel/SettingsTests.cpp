// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "UWAutoLabelSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelSettingsDefaults,
    "UEWorlds.AutoLabel.Settings.Defaults",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelSettingsDefaults::RunTest(const FString& Parameters)
{
    const UUWAutoLabelSettings* Settings = GetDefault<UUWAutoLabelSettings>();
    TestNotNull(TEXT("Settings CDO exists"), Settings);
    TestEqual(TEXT("Default backend URL"), Settings->BackendBaseUrl, FString(TEXT("http://localhost:8150")));
    TestTrue(TEXT("Default prefer local CLIP"), Settings->bPreferLocalCLIP);
    TestEqual(TEXT("Default max concurrent requests"), Settings->MaxConcurrentRequests, 4);
    TestEqual(TEXT("Default JPEG quality"), Settings->JpegQuality, 90);
    TestEqual(TEXT("Default schema version"), Settings->SchemaVersion, 1);
    TestTrue(TEXT("Default allow share cache"), Settings->bAllowShareCache);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
