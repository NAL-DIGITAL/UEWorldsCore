// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "TagProfile/UWTagProfile.h"

struct UWAUTOLABEL_API FUWConfidenceGate
{
    /** True if axis is missing from profile OR confidence below threshold.
     *  If axis has no threshold entry, defaults to 0.7. */
    static bool NeedsAdvance(const FUWTagProfile& Profile, FName Axis,
        const TMap<FName, float>& Thresholds);

    /** True if any axis in `RequiredAxes` needs advance. */
    static bool AnyNeedsAdvance(const FUWTagProfile& Profile,
        const TArray<FName>& RequiredAxes, const TMap<FName, float>& Thresholds);
};
