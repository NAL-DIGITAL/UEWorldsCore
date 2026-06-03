// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "Modules/ModuleManager.h"
#include "UWAutoLabel.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAutoLabelModuleLoaded,
    "UEWorlds.AutoLabel.Module.Loaded",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAutoLabelModuleLoaded::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("UWAutoLabel module is loaded"),
        FModuleManager::Get().IsModuleLoaded(TEXT("UWAutoLabel")));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
