// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

struct UWAUTOLABEL_API FUWCoverCandidate
{
    FVector Position = FVector::ZeroVector;
    float SurfaceHeightCm = 0.f;
    float SurfaceWidthCm = 0.f;
    bool HasLineOfSightToNeighbor = false;
};

struct UWAUTOLABEL_API FUWVantageCandidate
{
    FVector Position = FVector::ZeroVector;
    float HeightAboveMedianCm = 0.f;
    float LOSCoverageRatio = 0.f;
};

struct UWAUTOLABEL_API FUWCoverVantageProbes
{
    static constexpr float MinCoverHeightCm = 80.f;
    static constexpr float MinCoverWidthCm = 60.f;
    static constexpr float MinVantageHeightCm = 150.f;
    static constexpr float MinLOSRatio = 0.5f;

    static bool IsCover(const FUWCoverCandidate& C);
    static bool IsVantage(const FUWVantageCandidate& V);
};
