// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

struct UWAUTOLABEL_API FUWReverbZoneFitter
{
    /** Small <= 80 m³, Medium <= 1500 m³, Large > 1500 m³ (cm internally). */
    static FName ClassifyZoneSize(const FBox& Volume);
};
