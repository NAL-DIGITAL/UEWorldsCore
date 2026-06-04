// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Capture/UWCaptureCache.h"
#include "UWStageContext.generated.h"

class UStaticMesh;
class UWorld;

USTRUCT()
struct UWAUTOLABEL_API FUWStageContext
{
    GENERATED_BODY()

    /** Mesh under analysis (nullable for scene-level stages). */
    UPROPERTY()
    TWeakObjectPtr<UStaticMesh> Mesh;

    /** Actor instance under analysis (nullable). */
    UPROPERTY()
    TWeakObjectPtr<AActor> Actor;

    /** World (required for visual capture). */
    UPROPERTY()
    TWeakObjectPtr<UWorld> World;

    /** Allowed tags per axis — schema white-list sent to backend. */
    UPROPERTY()
    TMap<FName, FGameplayTagContainer> AllowedTags;

    /** Per-axis confidence thresholds (already-resolved from settings). */
    UPROPERTY()
    TMap<FName, float> GateThresholds;

    /** Shared capture cache across stages in this cascade run. */
    TSharedPtr<FUWCaptureCache> Captures;
};
