// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

struct UWAUTOLABEL_API FUWPBRStatistics
{
    float MetallicMean = 0.f;
    float MetallicVar = 0.f;
    float RoughnessMean = 0.f;
    float RoughnessVar = 0.f;
    FLinearColor AlbedoDominant = FLinearColor::Black;
    float EmissiveMean = 0.f;
};
