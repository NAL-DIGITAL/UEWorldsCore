// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Probes/UWAffordanceSocket.h"

struct UWAUTOLABEL_API FUWHorizontalFace
{
    FVector Center = FVector::ZeroVector;
    FVector Normal = FVector::UpVector;
    float Width = 0.f;
    float Depth = 0.f;
};

struct UWAUTOLABEL_API FUWSittableProbe
{
    /** Min seat height above floor, in cm. */
    static constexpr float MinSeatHeightCm = 35.f;
    static constexpr float MaxSeatHeightCm = 55.f;
    static constexpr float MinSeatDimCm = 35.f;

    /** Evaluate a list of horizontal faces, appending sit sockets for qualifying ones. */
    static void EvaluateFaces(const TArray<FUWHorizontalFace>& Faces,
                              float FloorZ,
                              TArray<FUWAffordanceSocket>& OutSockets);

    /** Static-mesh-based probe: fabricates a single candidate from the mesh bounding box.
     *  Returns count of sockets appended. Phase 2 heuristic — real triangle-walking
     *  comes in a Phase 3 refinement. */
    static int32 ProbeMesh(class UStaticMesh* Mesh, float FloorZ,
        TArray<FUWAffordanceSocket>& OutSockets);
};
