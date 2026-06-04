// Copyright NALWorlds Team. All Rights Reserved.
#include "Scene/UWLightingAggregator.h"

FUWLightingResult FUWLightingAggregator::Aggregate(
    const TArray<FUWLightSample>& Samples, float Bright, float Dark)
{
    FUWLightingResult R;
    for (const FUWLightSample& S : Samples)
    {
        if (S.Lumens >= Bright)      R.BrightZones.Add(S.Position);
        else if (S.Lumens <= Dark)   R.DarkZones.Add(S.Position);
        if (S.Switchable)            ++R.SwitchableCount;
    }
    return R;
}
