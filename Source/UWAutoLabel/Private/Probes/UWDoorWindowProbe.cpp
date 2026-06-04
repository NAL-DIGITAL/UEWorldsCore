// Copyright NALWorlds Team. All Rights Reserved.
#include "Probes/UWDoorWindowProbe.h"
#include "GameplayTagContainer.h"

bool FUWDoorWindowProbe::MatchesDoor(const FUWWallFeature& F)
{
    if (F.IsHole) return false;
    if (!F.WallAdjacent) return false;
    const FVector S = F.Bounds.GetSize();
    const float MinDim = FMath::Min3(S.X, S.Y, S.Z);
    if (MinDim > 15.f) return false;          // not thin
    if (S.Z < 150.f) return false;            // not tall
    const float WideDim = (MinDim == S.X) ? FMath::Max(S.Y, S.Z) :
                          (MinDim == S.Y) ? FMath::Max(S.X, S.Z) :
                                            FMath::Max(S.X, S.Y);
    return WideDim >= 60.f;
}

bool FUWDoorWindowProbe::MatchesWindow(const FUWWallFeature& F)
{
    if (!F.IsHole) return false;
    if (!F.WallAdjacent) return false;
    const FVector S = F.Bounds.GetSize();
    const float HoleWidth = FMath::Max(S.X, S.Y);
    const float HoleHeight = S.Z;
    return HoleWidth >= 60.f && HoleHeight >= 40.f;
}

void FUWDoorWindowProbe::EvaluateFeatures(const TArray<FUWWallFeature>& Features,
    TArray<FUWAffordanceSocket>& Out)
{
    const FGameplayTag OpenTag =
        FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Openable"), /*ErrorIfNotFound=*/false);
    int32 DoorIdx = 0, WinIdx = 0;
    for (const FUWWallFeature& F : Features)
    {
        if (MatchesDoor(F))
        {
            FUWAffordanceSocket S;
            S.Name = FName(*FString::Printf(TEXT("Door_%d"), DoorIdx++));
            S.LocalTransform = FTransform(F.Bounds.GetCenter());
            S.Confidence = 0.7f;
            S.Source = FName(TEXT("heuristic"));
            S.AffordanceTag = OpenTag;
            Out.Add(MoveTemp(S));
        }
        else if (MatchesWindow(F))
        {
            FUWAffordanceSocket S;
            S.Name = FName(*FString::Printf(TEXT("Window_%d"), WinIdx++));
            S.LocalTransform = FTransform(F.Bounds.GetCenter());
            S.Confidence = 0.7f;
            S.Source = FName(TEXT("heuristic"));
            S.AffordanceTag = OpenTag;
            Out.Add(MoveTemp(S));
        }
    }
}
