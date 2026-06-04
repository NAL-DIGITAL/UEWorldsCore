#include "ShareCacheTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TagProfile/UWTagProfileStore.h"
#include "TagProfile/UWTagProfile.h"
#include "UWAutoLabelSettings.h"
#include "GameplayTagContainer.h"
#include "Engine/Engine.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWShareCacheRoundTripTest,
    "UEWorlds.AutoLabel.ShareCache.MockRoundTrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWShareCacheRoundTripTest::RunTest(const FString&)
{
    UUWTagProfileStore* Store = GEngine->GetEngineSubsystem<UUWTagProfileStore>();
    TestNotNull(TEXT("store"), Store);
    if (!Store) return false;

    UUWAutoLabelSettings* M = GetMutableDefault<UUWAutoLabelSettings>();
    const bool bWasEnabled = M->bEnableShareCache;
    M->bEnableShareCache = true;

    Store->SetMockShareCacheTransportForTests(
        FUWShareCacheTransport::CreateLambda(
            [](const FString& Hash, FUWTagProfile& Out, bool& bFound)
            {
                if (Hash == TEXT("sha:abc"))
                {
                    Out.ContentHash = Hash;
                    FUWAxisProfile A;
                    A.Source = FName(TEXT("share-cache"));
                    A.Confidence = 0.9f;
                    A.Tags.AddTag(FGameplayTag::RequestGameplayTag(
                        TEXT("UW.Taxonomy.Category.Furniture.Chair"), false));
                    Out.SetAxis(FName(TEXT("Taxonomy")), A, FName(TEXT("ShareCache")));
                    bFound = true;
                }
                else
                {
                    bFound = false;
                }
            }));

    FUWTagProfile Hit;
    TestTrue(TEXT("share-cache hit"), Store->TryShareCacheLookup(TEXT("sha:abc"), Hit));
    TestEqual(TEXT("hash"), Hit.ContentHash, FString(TEXT("sha:abc")));

    FUWTagProfile Miss;
    TestFalse(TEXT("share-cache miss"), Store->TryShareCacheLookup(TEXT("sha:none"), Miss));

    Store->ClearMockShareCacheTransportForTests();
    M->bEnableShareCache = bWasEnabled;
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWShareCacheDisabledTest,
    "UEWorlds.AutoLabel.ShareCache.DisabledNoMockCall",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWShareCacheDisabledTest::RunTest(const FString&)
{
    UUWTagProfileStore* Store = GEngine->GetEngineSubsystem<UUWTagProfileStore>();
    if (!Store) return false;

    UUWAutoLabelSettings* M = GetMutableDefault<UUWAutoLabelSettings>();
    const bool bWasEnabled = M->bEnableShareCache;
    M->bEnableShareCache = false;

    bool bMockWasCalled = false;
    Store->SetMockShareCacheTransportForTests(
        FUWShareCacheTransport::CreateLambda(
            [&bMockWasCalled](const FString&, FUWTagProfile&, bool& bFound)
            {
                bMockWasCalled = true;
                bFound = true;
            }));
    FUWTagProfile Hit;
    TestFalse(TEXT("disabled -> no hit"),
        Store->TryShareCacheLookup(TEXT("sha:abc"), Hit));
    TestFalse(TEXT("disabled -> mock not invoked"), bMockWasCalled);

    Store->ClearMockShareCacheTransportForTests();
    M->bEnableShareCache = bWasEnabled;
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
