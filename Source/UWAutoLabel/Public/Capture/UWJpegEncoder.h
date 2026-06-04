// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

struct UWAUTOLABEL_API FUWJpegEncoder
{
    /** RGBA8 pixels → JPEG → base64. Returns false if input empty or encoder unavailable. */
    static bool EncodeRgbaToBase64(const TArray<uint8>& RgbaPixels,
        int32 Width, int32 Height, int32 Quality, FString& OutBase64);
};
