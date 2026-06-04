// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "PBR/UWPBRStatistics.h"

struct UWAUTOLABEL_API FUWPBRClassifier
{
    /** Heuristic mapping from PBR stats to a Material tag.
     *  Returns invalid tag + Confidence=0 if no rule fires confidently. */
    static FGameplayTag ClassifyMaterial(const FUWPBRStatistics& Stats, float& OutConfidence);

    /** True if emissive intensity exceeds threshold → Function.LightSource candidate. */
    static bool IsLightSource(const FUWPBRStatistics& Stats);
};
