// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"

struct UWAUTOLABEL_API FUWNavGraph
{
    TArray<FVector> NodePositions;
    TArray<TPair<int32, int32>> Edges;
};

struct UWAUTOLABEL_API FUWNavTopologyResult
{
    TArray<int32> DeadEndNodes;
    TArray<int32> ChokeNodes;
    TArray<TArray<int32>> Loops;  // detected cycles (Phase 2 stub)
};

struct UWAUTOLABEL_API FUWNavMeshTopology
{
    /** Classifies each node: dead-end (degree <= 1) and choke (articulation point). */
    static FUWNavTopologyResult Classify(const FUWNavGraph& Graph);
};
