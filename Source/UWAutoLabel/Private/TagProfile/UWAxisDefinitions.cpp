// Copyright NALWorlds Team. All Rights Reserved.

#include "TagProfile/UWAxisDefinitions.h"

namespace UWAutoLabelAxes
{
    const FName Taxonomy(TEXT("Taxonomy"));
    const FName Material(TEXT("Material"));
    const FName Function(TEXT("Function"));
    const FName Affordance(TEXT("Affordance"));
    const FName Physics(TEXT("Physics"));
    const FName AudioSurface(TEXT("Audio.Surface"));
    const FName Spatial(TEXT("Spatial"));
    const FName Reaction(TEXT("Reaction"));
    const FName Hazard(TEXT("Hazard"));

    const TArray<FName>& All()
    {
        static const TArray<FName> AxisList = {
            Taxonomy, Material, Function, Affordance, Physics,
            AudioSurface, Spatial, Reaction, Hazard
        };
        return AxisList;
    }

    const TMap<FName, float>& GetDefaultGateThresholds()
    {
        static const TMap<FName, float> Thresholds = {
            { Taxonomy,     0.85f },
            { Material,     0.70f },
            { Function,     0.80f },
            { Affordance,   0.70f },
            { Physics,      0.60f },
            { AudioSurface, 0.60f },
            { Spatial,      0.70f },
            { Reaction,     0.60f },
            { Hazard,       0.70f }
        };
        return Thresholds;
    }
}
