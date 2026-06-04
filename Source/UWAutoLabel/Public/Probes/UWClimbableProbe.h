// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Probes/UWAffordanceSocket.h"

struct UWAUTOLABEL_API FUWVerticalFace
{
    FVector Center = FVector::ZeroVector;
    FVector Normal = FVector::ForwardVector;
    float Height = 0.f;
    float Width = 0.f;
    bool LandingTopExists = false;
};

struct UWAUTOLABEL_API FUWClimbableProbe
{
    static constexpr float MinHeightCm = 150.f;
    static constexpr float MinWidthCm = 50.f;

    static void EvaluateFaces(const TArray<FUWVerticalFace>& Faces,
                              TArray<FUWAffordanceSocket>& OutSockets);
};
