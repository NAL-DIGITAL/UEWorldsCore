// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Probes/UWAffordanceSocket.h"

struct UWAUTOLABEL_API FUWWallFeature
{
    FBox Bounds = FBox(EForceInit::ForceInit);
    bool IsHole = false;         // empty volume in a wall
    bool WallAdjacent = true;    // touches a wall mesh
};

struct UWAUTOLABEL_API FUWDoorWindowProbe
{
    /** Door: thin (<=15cm), tall (>=150cm), wide (>=60cm) solid feature. */
    static bool MatchesDoor(const FUWWallFeature& F);

    /** Window: hole in wall, width >=60cm, height >=40cm. */
    static bool MatchesWindow(const FUWWallFeature& F);

    static void EvaluateFeatures(const TArray<FUWWallFeature>& Features,
                                 TArray<FUWAffordanceSocket>& OutSockets);
};
