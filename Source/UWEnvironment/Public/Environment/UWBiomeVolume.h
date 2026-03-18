// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWBiomeVolume.generated.h"

class UBoxComponent;
class UUWBiomeData;

/**
 * AUWBiomeVolume — Defines a biome region in the world using a box volume.
 * Registers with UUWBiomeSubsystem on BeginPlay so the subsystem can query
 * which biome a location belongs to. Supports priority-based overlap resolution
 * and a blend distance for smooth transitions between adjacent biomes.
 */
UCLASS(Blueprintable)
class UWENVIRONMENT_API AUWBiomeVolume : public AActor
{
	GENERATED_BODY()

public:
	AUWBiomeVolume();

	// ========== Components ==========

	/** Box component defining the spatial extent of this biome region */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> BiomeExtent;

	// ========== Configuration ==========

	/** Data asset describing this biome's properties */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome")
	TObjectPtr<UUWBiomeData> BiomeData;

	/** Priority for overlap resolution (higher value wins when volumes overlap) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome")
	int32 Priority = 0;

	/** Distance from the volume edge where blending with neighboring biomes occurs (cm) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome", meta = (ClampMin = "0.0"))
	float BlendDistance = 500.0f;

	/** If true, this biome acts as the fallback when a location is not inside any volume */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome")
	bool bIsDefaultBiome = false;

	// ========== Functions ==========

	/** Returns true if the given world-space location is inside the biome extent */
	UFUNCTION(BlueprintPure, Category = "UW Biome")
	bool ContainsLocation(const FVector& InLocation) const;

	/**
	 * Returns the blend weight for a given location:
	 * 1.0 = fully inside (beyond blend distance from edges)
	 * 0.0 = outside the volume
	 * 0.0-1.0 = in the blend transition zone at the edges
	 */
	UFUNCTION(BlueprintPure, Category = "UW Biome")
	float GetBlendWeight(const FVector& InLocation) const;

	/** Get the biome tag from the assigned BiomeData (empty tag if no data) */
	UFUNCTION(BlueprintPure, Category = "UW Biome")
	FGameplayTag GetBiomeTag() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/**
	 * Compute the signed distance from InLocation to the surface of the box volume.
	 * Negative = inside the box, positive = outside the box.
	 * Value represents distance in cm from the nearest face.
	 */
	float ComputeSignedDistanceToSurface(const FVector& InLocation) const;
};
