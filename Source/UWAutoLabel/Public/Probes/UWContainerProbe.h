// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Probes/UWAffordanceSocket.h"

struct UWAUTOLABEL_API FUWCavity
{
    FVector Center = FVector::ZeroVector;
    FVector Extent = FVector::ZeroVector;
    bool HasOpenTop = false;
    bool HasDrawerOpening = false;
};

struct UWAUTOLABEL_API FUWContainerProbe
{
    static constexpr float MinCavityVolumeCm3 = 8000.f;  // ~20x20x20

    static void EvaluateCavities(const TArray<FUWCavity>& Cavities,
                                 TArray<FUWAffordanceSocket>& OutSockets);
};
