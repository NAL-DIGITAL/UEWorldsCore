// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "PBR/UWPBRStatistics.h"

class UMaterialInterface;
class UWorld;

struct UWAUTOLABEL_API FUWPBRSampler
{
    /** Read M (metallic in R) / R (roughness in G) pixel buffer → stats.
     *  Convention: R=metallic, G=roughness, B/A=albedo channels. */
    static FUWPBRStatistics ComputeFromMetallicRoughness(
        const TArray<FLinearColor>& Pixels, int32 Width, int32 Height);

    /** Sample a material's first usable texture mip0 via PlatformData lock.
     *  Returns true on success. Sample size clamped to [4, 256]. */
    static bool SampleMaterial(UMaterialInterface* Material, UWorld* World,
        int32 SampleSize, FUWPBRStatistics& OutStats);
};
