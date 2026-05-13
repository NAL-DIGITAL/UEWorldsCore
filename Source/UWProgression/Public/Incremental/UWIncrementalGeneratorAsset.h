// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Incremental/UWIncrementalTypes.h"
#include "UWIncrementalGeneratorAsset.generated.h"

class UTexture2D;

/**
 * Authoring asset bundling a generator definition with its upgrade tree.
 *
 * Designers create one of these per "building" in an idle game. The
 * UUWIncrementalSubsystem ingests it through RegisterFromAsset(); afterwards
 * the asset is purely static data — runtime state lives in the subsystem.
 */
UCLASS(BlueprintType)
class UWPROGRESSION_API UUWIncrementalGeneratorAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Incremental")
	FUWGeneratorData Data;

	/** UI icon — kept as a soft pointer to avoid forcing texture loads when scanning a directory of assets. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Incremental|Presentation")
	TSoftObjectPtr<UTexture2D> Icon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Incremental|Presentation")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Incremental|Presentation", meta = (MultiLine = "true"))
	FText Description;

	/** Linear list of upgrades available for this generator. Order is the UI order. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|Incremental")
	TArray<FUWUpgradeData> UpgradePath;

	/** PrimaryAssetType bucket so designers can scan the asset registry by type. */
	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("IncrementalGenerator"), GetFName());
	}
};
