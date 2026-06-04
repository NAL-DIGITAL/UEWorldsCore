// Copyright NALWorlds Team. All Rights Reserved.
#include "Scene/UWCoverVantageProbes.h"

bool FUWCoverVantageProbes::IsCover(const FUWCoverCandidate& C)
{
    if (C.SurfaceHeightCm < MinCoverHeightCm) return false;
    if (C.SurfaceWidthCm < MinCoverWidthCm) return false;
    return C.HasLineOfSightToNeighbor;
}

bool FUWCoverVantageProbes::IsVantage(const FUWVantageCandidate& V)
{
    if (V.HeightAboveMedianCm < MinVantageHeightCm) return false;
    return V.LOSCoverageRatio >= MinLOSRatio;
}
