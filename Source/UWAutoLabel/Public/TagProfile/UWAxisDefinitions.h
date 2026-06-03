// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

namespace UWAutoLabelAxes
{
    UWAUTOLABEL_API extern const FName Taxonomy;
    UWAUTOLABEL_API extern const FName Material;
    UWAUTOLABEL_API extern const FName Function;
    UWAUTOLABEL_API extern const FName Affordance;
    UWAUTOLABEL_API extern const FName Physics;
    UWAUTOLABEL_API extern const FName AudioSurface;
    UWAUTOLABEL_API extern const FName Spatial;
    UWAUTOLABEL_API extern const FName Reaction;
    UWAUTOLABEL_API extern const FName Hazard;

    /** All axes in canonical order (for iteration). */
    UWAUTOLABEL_API const TArray<FName>& All();

    /** Default per-axis confidence threshold for the gate. */
    UWAUTOLABEL_API const TMap<FName, float>& GetDefaultGateThresholds();
}
