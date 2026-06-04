// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

struct UWAUTOLABEL_API FUWSpatialClusterer
{
    /** Classic DBSCAN on 3D points. Returns cluster count; OutLabels has
     *  cluster index (0..N-1) or -1 for noise per point. */
    static int32 DBSCAN(const TArray<FVector>& Points, float EpsCm, int32 MinPts,
        TArray<int32>& OutLabels);
};
