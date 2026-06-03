// Copyright NALWorlds Team. All Rights Reserved.

#include "Cascade/UWConfidenceGate.h"

namespace
{
    constexpr float DefaultThreshold = 0.7f;
}

bool FUWConfidenceGate::NeedsAdvance(const FUWTagProfile& Profile, FName Axis,
    const TMap<FName, float>& Thresholds)
{
    const float Threshold = Thresholds.Contains(Axis) ? Thresholds.FindChecked(Axis) : DefaultThreshold;
    const FUWAxisProfile* Got = Profile.FindAxis(Axis);
    if (!Got)
    {
        return true;
    }
    return Got->Confidence < Threshold;
}

bool FUWConfidenceGate::AnyNeedsAdvance(const FUWTagProfile& Profile,
    const TArray<FName>& RequiredAxes, const TMap<FName, float>& Thresholds)
{
    for (FName Axis : RequiredAxes)
    {
        if (NeedsAdvance(Profile, Axis, Thresholds))
        {
            return true;
        }
    }
    return false;
}
