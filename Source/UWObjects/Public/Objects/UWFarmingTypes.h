// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "UWFarmingTypes.generated.h"

/**
 * State of a crop growing in a farm plot.
 */
UENUM(BlueprintType)
enum class EUWCropState : uint8
{
	/** No crop planted */
	Empty,
	/** Seed has been planted, awaiting growth */
	Planted,
	/** Crop is actively growing */
	Growing,
	/** Crop has fully matured (synonym for Harvestable) */
	Mature,
	/** Crop died from lack of water */
	Withered,
	/** Crop is ready to be harvested */
	Harvestable
};

/**
 * Season preference for crop growth multiplier.
 * Maps conceptually to EUWSeason from UWEnvironment, but defined here
 * to avoid a module dependency. Use signals or Blueprint to sync the
 * actual world season into UWFarmPlot::CurrentSeason.
 */
UENUM(BlueprintType)
enum class EUWSeasonPreference : uint8
{
	/** Grows equally well in any season */
	Any,
	Spring,
	Summer,
	Autumn,
	Winter
};

/**
 * Definition of a crop type that can be planted in a UWFarmPlot.
 * Stored in UWCropDatabase data assets and referenced by CropID.
 */
USTRUCT(BlueprintType)
struct UWOBJECTS_API FUWCropDefinition
{
	GENERATED_BODY()

	/** Unique identifier for this crop type */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Crop")
	FName CropID;

	/** Display name shown in UI */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Crop")
	FText CropName;

	/** Inventory item ID for the seed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Crop")
	FName SeedItemID;

	/** Inventory item ID yielded on harvest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Crop")
	FName HarvestItemID;

	/** Minimum yield when harvested */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Crop", meta = (ClampMin = "1"))
	int32 HarvestAmountMin = 1;

	/** Maximum yield when harvested */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Crop", meta = (ClampMin = "1"))
	int32 HarvestAmountMax = 3;

	/** Seconds from planted to harvestable at base rate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Growth", meta = (ClampMin = "1.0"))
	float GrowthTime = 120.0f;

	/** Number of distinct visual growth stages */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Growth", meta = (ClampMin = "1"))
	int32 GrowthStages = 4;

	/** If true, crop requires watering to grow */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Water")
	bool bRequiresWatering = true;

	/** Moisture drained per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Water", meta = (ClampMin = "0.0"))
	float WaterDrainRate = 0.5f;

	/** Moisture level below which growth pauses */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Water", meta = (ClampMin = "0.0"))
	float WaterThreshold = 20.0f;

	/** Season in which this crop grows fastest */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Season")
	EUWSeasonPreference PreferredSeason = EUWSeasonPreference::Any;

	/** Growth speed multiplier when in the preferred season */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Season", meta = (ClampMin = "1.0"))
	float SeasonGrowthMultiplier = 1.5f;

	/** If true, crop dies when left un-watered for too long */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Wither")
	bool bCanWither = true;

	/** Seconds without water before the crop withers (0 moisture must be sustained this long) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Wither", meta = (ClampMin = "0.0"))
	float WitherTime = 300.0f;

	/** Optional meshes for each growth stage (index 0 = just planted, last = near-mature) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Visual")
	TArray<TSoftObjectPtr<UStaticMesh>> GrowthMeshes;

	/** Mesh displayed when the crop is mature / harvestable */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Visual")
	TSoftObjectPtr<UStaticMesh> MatureMesh;

	/** Mesh displayed when the crop has withered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Visual")
	TSoftObjectPtr<UStaticMesh> WitheredMesh;
};
