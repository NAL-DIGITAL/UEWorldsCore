// Copyright NALWorlds Team. All Rights Reserved.
#include "Scene/UWNavMeshTopology.h"

namespace
{
    void BuildAdj(const FUWNavGraph& G, TArray<TArray<int32>>& Adj)
    {
        Adj.SetNum(G.NodePositions.Num());
        for (const TPair<int32, int32>& E : G.Edges)
        {
            if (Adj.IsValidIndex(E.Key))   Adj[E.Key].Add(E.Value);
            if (Adj.IsValidIndex(E.Value)) Adj[E.Value].Add(E.Key);
        }
    }

    // Iterative Tarjan articulation point detection.
    // A node is reported as a "choke" only when its removal splits the graph
    // into components that are each non-trivial (subtree size >= 2 on at least
    // one side of the cut). Pure dead-end chains (degree-2 between leaves) are
    // intentionally NOT classified as chokes — they have no tactical meaning.
    void FindArticulationPoints(const TArray<TArray<int32>>& Adj, TSet<int32>& Out)
    {
        const int32 N = Adj.Num();
        TArray<int32> Disc;     Disc.Init(-1, N);
        TArray<int32> Low;      Low.Init(-1, N);
        TArray<int32> Parent;   Parent.Init(-1, N);
        TArray<int32> Subtree;  Subtree.Init(1, N);   // size of DFS subtree rooted here
        TArray<bool>  IsArt;    IsArt.Init(false, N);
        int32 Timer = 0;

        for (int32 Start = 0; Start < N; ++Start)
        {
            if (Disc[Start] != -1) continue;
            int32 Children = 0;
            int32 RootMaxSplitSubtree = 0;
            TArray<TPair<int32, int32>> Stack;  // (node, neighbor-iter index)
            Stack.Add({Start, 0});
            Disc[Start] = Low[Start] = Timer++;
            while (Stack.Num() > 0)
            {
                int32 U = Stack.Last().Key;
                int32& It = Stack.Last().Value;
                if (It < Adj[U].Num())
                {
                    const int32 V = Adj[U][It++];
                    if (Disc[V] == -1)
                    {
                        Parent[V] = U; Disc[V] = Low[V] = Timer++;
                        if (U == Start) ++Children;
                        Stack.Add({V, 0});
                    }
                    else if (V != Parent[U])
                    {
                        Low[U] = FMath::Min(Low[U], Disc[V]);
                    }
                }
                else
                {
                    Stack.Pop();
                    if (Stack.Num() > 0)
                    {
                        const int32 P = Stack.Last().Key;
                        Low[P] = FMath::Min(Low[P], Low[U]);
                        Subtree[P] += Subtree[U];
                        if (P != Start && Low[U] >= Disc[P])
                        {
                            // Subtree at U becomes an isolated component on
                            // removing P. Only flag P as a choke if BOTH sides
                            // are non-trivial (>= 2 nodes).
                            if (Subtree[U] >= 2) IsArt[P] = true;
                        }
                        else if (P == Start)
                        {
                            RootMaxSplitSubtree = FMath::Max(RootMaxSplitSubtree, Subtree[U]);
                        }
                    }
                }
            }
            // Root is a choke only if it has multiple children AND at least
            // one resulting partition has >= 2 nodes (the other side, which
            // is Subtree[Start] - 1 - maxChildSubtree, also must be >= 2).
            if (Children > 1)
            {
                const int32 OtherSide = Subtree[Start] - 1 - RootMaxSplitSubtree;
                if (RootMaxSplitSubtree >= 2 && OtherSide >= 2) IsArt[Start] = true;
            }
        }
        for (int32 i = 0; i < N; ++i) if (IsArt[i]) Out.Add(i);
    }
}

FUWNavTopologyResult FUWNavMeshTopology::Classify(const FUWNavGraph& G)
{
    FUWNavTopologyResult R;
    TArray<TArray<int32>> Adj; BuildAdj(G, Adj);
    for (int32 i = 0; i < Adj.Num(); ++i)
    {
        if (Adj[i].Num() <= 1) R.DeadEndNodes.Add(i);
    }
    TSet<int32> Art; FindArticulationPoints(Adj, Art);
    R.ChokeNodes = Art.Array();
    return R;
}
