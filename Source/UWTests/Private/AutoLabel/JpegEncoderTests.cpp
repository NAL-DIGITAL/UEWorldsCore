// Copyright NALWorlds Team. All Rights Reserved.

#include "JpegEncoderTests.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Capture/UWJpegEncoder.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWJpegEncoderTest,
    "UEWorlds.AutoLabel.Capture.JpegEncoder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWJpegEncoderTest::RunTest(const FString&)
{
    TArray<uint8> Pixels;
    Pixels.SetNumZeroed(4 * 4 * 4);
    for (int32 i = 0; i < Pixels.Num(); i += 4)
    {
        Pixels[i+0] = 255; Pixels[i+1] = 0; Pixels[i+2] = 0; Pixels[i+3] = 255;
    }
    FString Base64;
    const bool bOk = FUWJpegEncoder::EncodeRgbaToBase64(Pixels, 4, 4, 90, Base64);
    TestTrue(TEXT("encode ok"), bOk);
    TestTrue(TEXT("base64 non-empty"), !Base64.IsEmpty());
    TestTrue(TEXT("base64 starts with JPEG SOI marker"), Base64.StartsWith(TEXT("/9j/")));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUWJpegEncoderEmptyTest,
    "UEWorlds.AutoLabel.Capture.JpegEncoderEmpty",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags_ApplicationContextMask
    | EAutomationTestFlags::ProductFilter)

bool FUWJpegEncoderEmptyTest::RunTest(const FString&)
{
    TArray<uint8> Pixels;
    FString Base64;
    const bool bOk = FUWJpegEncoder::EncodeRgbaToBase64(Pixels, 0, 0, 90, Base64);
    TestFalse(TEXT("empty input rejected"), bOk);
    TestTrue(TEXT("base64 empty on failure"), Base64.IsEmpty());
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
