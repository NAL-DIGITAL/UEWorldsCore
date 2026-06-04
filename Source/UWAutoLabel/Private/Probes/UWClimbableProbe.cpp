// Copyright NALWorlds Team. All Rights Reserved.
#include "Probes/UWClimbableProbe.h"
#include "GameplayTagContainer.h"

void FUWClimbableProbe::EvaluateFaces(const TArray<FUWVerticalFace>& Faces,
    TArray<FUWAffordanceSocket>& Out)
{
    const FGameplayTag ClimbTag =
        FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Climbable"), /*ErrorIfNotFound=*/false);
    int32 Index = 0;
    for (const FUWVerticalFace& F : Faces)
    {
        if (F.Height < MinHeightCm) continue;
        if (F.Width < MinWidthCm) continue;
        // Normal must be horizontal (perpendicular to up).
        if (FMath::Abs(FVector::DotProduct(F.Normal, FVector::UpVector)) > 0.2f) continue;
        if (!F.LandingTopExists) continue;

        FUWAffordanceSocket S;
        S.Name = FName(*FString::Printf(TEXT("ClimbStart_%d"), Index));
        S.LocalTransform = FTransform(F.Center);
        S.Confidence = 0.75f;
        S.Source = FName(TEXT("heuristic"));
        S.AffordanceTag = ClimbTag;
        Out.Add(MoveTemp(S));
        ++Index;
    }
}
