#include "CaptureCacheTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Capture/UWCaptureCache.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWCaptureCacheRoundtripTest,
    "UEWorlds.AutoLabel.Capture.CacheRoundtrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWCaptureCacheRoundtripTest::RunTest(const FString&)
{
    FUWCaptureCache Cache;
    FUWCachedView V;
    V.Azimuth = 0.f; V.Elevation = 0.f;
    V.Width = 8; V.Height = 8;
    V.RgbaPixels.SetNumZeroed(8*8*4);
    TArray<FUWCachedView> Views;
    Views.Add(MoveTemp(V));
    Cache.Put(TEXT("sha:abc"), MoveTemp(Views));
    const TArray<FUWCachedView>* Got = Cache.Get(TEXT("sha:abc"));
    TestNotNull(TEXT("hit"), Got);
    if (Got) { TestEqual(TEXT("view count"), Got->Num(), 1); }
    TestNull(TEXT("miss"), Cache.Get(TEXT("sha:none")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWCaptureCacheClearTest,
    "UEWorlds.AutoLabel.Capture.CacheClear",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWCaptureCacheClearTest::RunTest(const FString&)
{
    FUWCaptureCache Cache;
    TArray<FUWCachedView> Views;
    Views.Add({});
    Cache.Put(TEXT("k"), MoveTemp(Views));
    TestEqual(TEXT("num=1"), Cache.Num(), 1);
    Cache.Clear();
    TestEqual(TEXT("num=0"), Cache.Num(), 0);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
