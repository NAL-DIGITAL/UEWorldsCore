// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWBiomeComponent — tags a spherical region as belonging to a biome.
// Used by ecology / weather / spawning logic to determine "what biome am I in?".

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWBiomeComponent.generated.h"

UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent))
class UWECOSIM_API UUWBiomeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWBiomeComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome")
	FGameplayTag BiomeTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Biome", meta = (ClampMin = "0.0"))
	float RadiusCm = 5000.f;

	/**
	 * Query the biome at a world location.
	 * Returns the nearest registered UUWBiomeComponent's BiomeTag whose sphere contains Location.
	 * Defaults to UW.Biome.Grassland if no component covers the location.
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Biome", meta = (WorldContext = "WorldContextObject"))
	static FGameplayTag GetBiomeAt(const UObject* WorldContextObject, const FVector& Location);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	// Process-wide registry (rebuilt by Begin/EndPlay). World-keyed so PIE/separate worlds don't interfere.
	static TMap<TWeakObjectPtr<UWorld>, TArray<TWeakObjectPtr<UUWBiomeComponent>>> Registry;
};
