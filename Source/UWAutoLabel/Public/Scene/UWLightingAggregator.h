// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

struct UWAUTOLABEL_API FUWLightSample
{
    FVector Position = FVector::ZeroVector;
    float Lumens = 0.f;
    bool Switchable = false;
};

struct UWAUTOLABEL_API FUWLightingResult
{
    TArray<FVector> BrightZones;
    TArray<FVector> DarkZones;
    int32 SwitchableCount = 0;
};

struct UWAUTOLABEL_API FUWLightingAggregator
{
    static FUWLightingResult Aggregate(const TArray<FUWLightSample>& Samples,
        float BrightThreshold, float DarkThreshold);
};
