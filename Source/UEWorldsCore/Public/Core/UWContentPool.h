// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWContentPool.generated.h"

/** Single entry in a content pool — an asset/class with tags and weight. */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWContentEntry
{
	GENERATED_BODY()

	/** Soft reference to any UObject asset (mesh, material, data asset, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSoftObjectPtr<UObject> Asset;

	/** Tags describing this content (taxonomy + property + affordance) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FGameplayTagContainer Tags;

	/** Selection weight for weighted random (higher = more likely) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.01"))
	float Weight = 1.0f;

	/** Intensity score for pacing (0=calm, 1=intense). Used by UWPacingCurve. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float IntensityScore = 0.5f;

	/** Class path for actor spawning (e.g., "/Script/UWObjects.UWPickup") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ClassPath;
};

/** Data asset containing a pool of tagged content entries.
 *  Used by UUWContentSelector for tag-based queries and weighted random selection. */
UCLASS(BlueprintType)
class UEWORLDSCORE_API UUWContentPool : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Content Pool")
	TArray<FUWContentEntry> Entries;
};
