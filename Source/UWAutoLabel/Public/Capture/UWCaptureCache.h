// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

struct UWAUTOLABEL_API FUWCachedView
{
    float Azimuth = 0.f;
    float Elevation = 0.f;
    int32 Width = 0;
    int32 Height = 0;
    TArray<uint8> RgbaPixels;
    FString JpegBase64;  // lazily filled by encoder pass
};

struct UWAUTOLABEL_API FUWCaptureCache
{
    void Put(const FString& ContentHash, TArray<FUWCachedView>&& Views);
    const TArray<FUWCachedView>* Get(const FString& ContentHash) const;
    void Clear();
    int32 Num() const { return Map.Num(); }

private:
    TMap<FString, TArray<FUWCachedView>> Map;
};
