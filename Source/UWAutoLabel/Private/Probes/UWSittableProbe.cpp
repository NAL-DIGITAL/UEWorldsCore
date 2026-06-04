// Copyright NALWorlds Team. All Rights Reserved.
#include "Probes/UWSittableProbe.h"
#include "Engine/StaticMesh.h"
#include "GameplayTagContainer.h"

void FUWSittableProbe::EvaluateFaces(const TArray<FUWHorizontalFace>& Faces, float FloorZ,
    TArray<FUWAffordanceSocket>& Out)
{
    const FGameplayTag SitTag =
        FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Sittable"), /*ErrorIfNotFound=*/false);
    int32 Index = 0;
    for (const FUWHorizontalFace& F : Faces)
    {
        const float HeightAboveFloor = F.Center.Z - FloorZ;
        if (HeightAboveFloor < MinSeatHeightCm) continue;
        if (HeightAboveFloor > MaxSeatHeightCm) continue;
        if (F.Width < MinSeatDimCm || F.Depth < MinSeatDimCm) continue;
        if (FVector::DotProduct(F.Normal, FVector::UpVector) < 0.9f) continue;

        FUWAffordanceSocket S;
        S.Name = FName(*FString::Printf(TEXT("Seat_%d"), Index));
        S.LocalTransform = FTransform(F.Center);
        S.Confidence = 0.8f;
        S.Source = FName(TEXT("heuristic"));
        S.AffordanceTag = SitTag;
        Out.Add(MoveTemp(S));
        ++Index;
    }
}

int32 FUWSittableProbe::ProbeMesh(UStaticMesh* Mesh, float FloorZ,
    TArray<FUWAffordanceSocket>& Out)
{
    if (!Mesh) return 0;
    const FBox Box = Mesh->GetBoundingBox();
    FUWHorizontalFace F;
    F.Center = FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Max.Z);
    F.Normal = FVector::UpVector;
    F.Width = Box.GetSize().X;
    F.Depth = Box.GetSize().Y;
    const int32 BeforeCount = Out.Num();
    EvaluateFaces({F}, FloorZ, Out);
    return Out.Num() - BeforeCount;
}
