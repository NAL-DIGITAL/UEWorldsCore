// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWSceneAnalyzer.generated.h"

USTRUCT(BlueprintType)
struct UWAUTOLABEL_API FUWSceneRegion
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadWrite, Category="AutoLabel") FBox Bounds = FBox(EForceInit::ForceInit);
    UPROPERTY(BlueprintReadWrite, Category="AutoLabel") FGameplayTagContainer Tags;
    UPROPERTY(BlueprintReadWrite, Category="AutoLabel") FString Caption;
    UPROPERTY(BlueprintReadWrite, Category="AutoLabel") float Confidence = 0.f;
};

USTRUCT(BlueprintType)
struct UWAUTOLABEL_API FUWSceneTags
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadWrite, Category="AutoLabel") TArray<FUWSceneRegion> SpatialRegions;
    UPROPERTY(BlueprintReadWrite, Category="AutoLabel") FGameplayTagContainer NavigationTags;
    UPROPERTY(BlueprintReadWrite, Category="AutoLabel") FGameplayTagContainer LightingTags;
    UPROPERTY(BlueprintReadWrite, Category="AutoLabel") FGameplayTagContainer ReverbTags;
    UPROPERTY(BlueprintReadWrite, Category="AutoLabel") FString RoomCaption;
};

UCLASS()
class UWAUTOLABEL_API UUWSceneAnalyzer : public UWorldSubsystem
{
    GENERATED_BODY()
public:
    /** Run all sub-analyses. Safe on null world (returns empty). */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    void AnalyzeWorld(UWorld* World, FUWSceneTags& OutTags) const;

    /** Cluster actor positions via DBSCAN and emit one FUWSceneRegion per cluster
     *  tagged UW.Spatial.Region.Room. Bounds derived from the cluster's point set. */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    void AnalyzeActorPositions(const TArray<FVector>& Positions,
        float EpsCm, int32 MinPts, FUWSceneTags& OutTags) const;

    /** Call /v1/label/scene-graph with an overview render + allowed tag whitelist.
     *  Appends Spatial-axis tags as FUWSceneRegion entries in InOutTags. */
    UFUNCTION(BlueprintCallable, Category="AutoLabel")
    void RequestRoomCaption(const FString& SceneImageBase64,
        const TMap<FName, FGameplayTagContainer>& AllowedTags,
        FUWSceneTags& InOutTags) const;
};
