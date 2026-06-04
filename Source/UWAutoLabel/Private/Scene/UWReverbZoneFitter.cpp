// Copyright NALWorlds Team. All Rights Reserved.
#include "Scene/UWReverbZoneFitter.h"

FName FUWReverbZoneFitter::ClassifyZoneSize(const FBox& V)
{
    const FVector S = V.GetSize();
    const float Cm3 = S.X * S.Y * S.Z;
    const float M3 = Cm3 / 1'000'000.f;
    if (M3 <= 80.f)   return FName(TEXT("Small"));
    if (M3 <= 1500.f) return FName(TEXT("Medium"));
    return FName(TEXT("Large"));
}
