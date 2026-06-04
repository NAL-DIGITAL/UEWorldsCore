// Copyright NALWorlds Team. All Rights Reserved.
#include "Scene/UWSpatialClusterer.h"

namespace
{
    void RegionQuery(const TArray<FVector>& P, int32 Idx, float EpsSq, TArray<int32>& Out)
    {
        Out.Reset();
        for (int32 j = 0; j < P.Num(); ++j)
        {
            if (FVector::DistSquared(P[Idx], P[j]) <= EpsSq) Out.Add(j);
        }
    }
}

int32 FUWSpatialClusterer::DBSCAN(const TArray<FVector>& Pts, float EpsCm, int32 MinPts,
    TArray<int32>& Labels)
{
    const int32 N = Pts.Num();
    Labels.Init(-1, N);
    if (N == 0) return 0;
    const float EpsSq = EpsCm * EpsCm;
    TArray<bool> Visited; Visited.Init(false, N);
    int32 ClusterId = 0;
    TArray<int32> Neigh;
    for (int32 i = 0; i < N; ++i)
    {
        if (Visited[i]) continue;
        Visited[i] = true;
        RegionQuery(Pts, i, EpsSq, Neigh);
        if (Neigh.Num() < MinPts) { Labels[i] = -1; continue; }
        Labels[i] = ClusterId;
        TArray<int32> Seed = Neigh;
        for (int32 k = 0; k < Seed.Num(); ++k)
        {
            const int32 Q = Seed[k];
            if (!Visited[Q])
            {
                Visited[Q] = true;
                TArray<int32> Q_neigh;
                RegionQuery(Pts, Q, EpsSq, Q_neigh);
                if (Q_neigh.Num() >= MinPts) { Seed.Append(Q_neigh); }
            }
            if (Labels[Q] < 0) { Labels[Q] = ClusterId; }
        }
        ++ClusterId;
    }
    return ClusterId;
}
