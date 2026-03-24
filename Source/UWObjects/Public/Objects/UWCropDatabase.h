// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Objects/UWFarmingTypes.h"
#include "UWCropDatabase.generated.h"

/**
 * UWCropDatabase - Data asset containing all available crop definitions.
 * Assign one instance in the project and reference it from UWFarmPlot actors
 * to look up crop data by CropID.
 */
UCLASS(BlueprintType)
class UWOBJECTS_API UUWCropDatabase : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** All crop definitions in this database */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Farming|Database")
	TArray<FUWCropDefinition> Crops;

	/**
	 * Find a crop definition by its CropID (C++ only).
	 * @return Pointer to the definition, or nullptr if not found.
	 *         Pointer is only valid for the lifetime of this asset.
	 */
	const FUWCropDefinition* FindCropByID(FName CropID) const;

	/**
	 * Find a crop definition by its CropID (Blueprint-friendly).
	 * @param CropID The ID to search for.
	 * @param OutCrop The found crop definition (only valid if return is true).
	 * @return true if the crop was found.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Database")
	bool FindCrop(FName CropID, FUWCropDefinition& OutCrop) const;

	/** Get all crop definitions */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Database")
	TArray<FUWCropDefinition> GetAllCrops() const { return Crops; }

	/**
	 * Get all crops that prefer a specific season.
	 * Crops with PreferredSeason == Any are always included.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Database")
	TArray<FUWCropDefinition> GetCropsBySeason(EUWSeasonPreference Season) const;

	// ========== UPrimaryDataAsset ==========
	virtual FPrimaryAssetId GetPrimaryAssetId() const override;
};
