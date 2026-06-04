#include "ConsoleSceneTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/IConsoleManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWAutoLabelConsoleSceneRegisteredTest,
    "UEWorlds.AutoLabel.Console.SceneRegistered",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWAutoLabelConsoleSceneRegisteredTest::RunTest(const FString&)
{
    IConsoleObject* Obj = IConsoleManager::Get().FindConsoleObject(TEXT("uw.AutoTag.Scene"));
    TestNotNull(TEXT("uw.AutoTag.Scene registered"), Obj);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
