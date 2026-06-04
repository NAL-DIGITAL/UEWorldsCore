// Copyright NALWorlds Team. All Rights Reserved.
#include "Scene/UWSceneAnalyzer.h"
#include "Engine/World.h"
#include "Scene/UWSpatialClusterer.h"
#include "Core/UWGameplayTags.h"

void UUWSceneAnalyzer::AnalyzeWorld(UWorld* World, FUWSceneTags& Out) const
{
    Out = FUWSceneTags();
    if (!World) return;
    // Sub-analyses wired in subsequent Phase 2 tasks (23-29).
}

void UUWSceneAnalyzer::AnalyzeActorPositions(const TArray<FVector>& Pts,
    float EpsCm, int32 MinPts, FUWSceneTags& Out) const
{
    TArray<int32> Labels;
    const int32 N = FUWSpatialClusterer::DBSCAN(Pts, EpsCm, MinPts, Labels);
    for (int32 c = 0; c < N; ++c)
    {
        FBox B(EForceInit::ForceInit);
        for (int32 i = 0; i < Pts.Num(); ++i)
        {
            if (Labels[i] == c) { B += Pts[i]; }
        }
        FUWSceneRegion R;
        R.Bounds = B;
        R.Tags.AddTag(UWTags::SpatialRegionRoom.GetTag());
        R.Confidence = 0.6f;
        Out.SpatialRegions.Add(R);
    }
}
