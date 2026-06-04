// Copyright NALWorlds Team. All Rights Reserved.
#include "Probes/UWContainerProbe.h"
#include "GameplayTagContainer.h"

void FUWContainerProbe::EvaluateCavities(const TArray<FUWCavity>& Cavities,
    TArray<FUWAffordanceSocket>& Out)
{
    const FGameplayTag StoreTag =
        FGameplayTag::RequestGameplayTag(TEXT("UW.Affordance.Hideable"), /*ErrorIfNotFound=*/false);
    int32 Index = 0;
    for (const FUWCavity& C : Cavities)
    {
        const float Vol = C.Extent.X * 2.f * C.Extent.Y * 2.f * C.Extent.Z * 2.f;
        if (Vol < MinCavityVolumeCm3) continue;
        if (!C.HasOpenTop && !C.HasDrawerOpening) continue;
        FUWAffordanceSocket S;
        S.Name = FName(*FString::Printf(TEXT("Storage_%d"), Index));
        S.LocalTransform = FTransform(C.Center);
        S.Confidence = 0.7f;
        S.Source = FName(TEXT("heuristic"));
        S.AffordanceTag = StoreTag;
        Out.Add(MoveTemp(S));
        ++Index;
    }
}
