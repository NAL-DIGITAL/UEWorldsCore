// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWBiomeData.generated.h"

class USoundBase;

/**
 * Weighted weather probability entry for a biome.
 * WeatherTag should match one of the UW.Weather.* tags.
 * Weight is relative — the system normalizes all weights in the array to sum to 1.0.
 */
USTRUCT(BlueprintType)
struct UWENVIRONMENT_API FUWWeatherWeight
{
	GENERATED_BODY()

	/** Weather tag (e.g. UW.Weather.Rain) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome", meta = (Categories = "UW.Weather"))
	FGameplayTag WeatherTag;

	/** Relative probability weight (higher = more likely) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome", meta = (ClampMin = "0.0"))
	float Weight = 1.0f;
};

/**
 * Rule for natural hazard spawning within a biome.
 */
USTRUCT(BlueprintType)
struct UWENVIRONMENT_API FUWBiomeHazardRule
{
	GENERATED_BODY()

	/** Actor class to spawn as a hazard */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome")
	TSubclassOf<AActor> HazardClass;

	/** Probability (0-1) of spawning when the interval triggers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpawnChance = 0.1f;

	/** Minimum time between spawn attempts in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome", meta = (ClampMin = "0.0"))
	float MinSpawnInterval = 30.0f;

	/** Maximum time between spawn attempts in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome", meta = (ClampMin = "0.0"))
	float MaxSpawnInterval = 120.0f;
};

/**
 * UUWBiomeData — Data asset defining the environmental properties of a biome.
 * Controls weather probabilities, visual atmosphere (fog, lighting), temperature,
 * movement modifiers, ambient audio, and resource/hazard rules.
 *
 * Assign to AUWBiomeVolume actors to define biome regions in the world.
 */
UCLASS(BlueprintType)
class UWENVIRONMENT_API UUWBiomeData : public UDataAsset
{
	GENERATED_BODY()

public:
	// ========== Identity ==========

	/** Display name of the biome */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Identity")
	FText BiomeName;

	/** Tag identifying this biome (e.g. UW.Biome.Forest) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Identity", meta = (Categories = "UW.Biome"))
	FGameplayTag BiomeTag;

	/** Which seasons affect this biome (empty = all seasons apply) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Identity", meta = (Categories = "UW.Season"))
	FGameplayTagContainer SeasonalVariants;

	// ========== Atmosphere ==========

	/** Tint applied to ambient lighting in this biome */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Atmosphere")
	FLinearColor AmbientLightTint = FLinearColor::White;

	/** Intensity multiplier for ambient lighting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Atmosphere", meta = (ClampMin = "0.0"))
	float AmbientLightIntensity = 1.0f;

	/** Base fog density for this biome */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Atmosphere", meta = (ClampMin = "0.0"))
	float FogDensity = 0.02f;

	/** Fog color for this biome */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Atmosphere")
	FLinearColor FogColor = FLinearColor(0.5f, 0.6f, 0.7f);

	// ========== Temperature ==========

	/** Base temperature in Celsius for this biome (before seasonal/time modifiers) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Temperature")
	float TemperatureBase = 20.0f;

	/** How much temperature swings across seasons (Celsius) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Temperature", meta = (ClampMin = "0.0"))
	float TemperatureVariance = 10.0f;

	// ========== Weather ==========

	/** Weighted weather probabilities for this biome */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Weather")
	TArray<FUWWeatherWeight> WeatherProbabilities;

	// ========== Hazards ==========

	/** Natural hazard spawn rules for this biome */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Hazards")
	TArray<FUWBiomeHazardRule> NaturalHazards;

	// ========== Resources ==========

	/** Tags for resources that can be harvested in this biome */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Resources", meta = (Categories = "UW"))
	TArray<FGameplayTag> AllowedResourceTags;

	// ========== Gameplay Modifiers ==========

	/** Multiplier for character movement speed in this biome (1.0 = normal) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Gameplay", meta = (ClampMin = "0.1", ClampMax = "3.0"))
	float MovementSpeedModifier = 1.0f;

	/** Multiplier for stamina drain rate in this biome (1.0 = normal, higher = faster drain) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Gameplay", meta = (ClampMin = "0.0", ClampMax = "5.0"))
	float StaminaDrainModifier = 1.0f;

	// ========== Audio ==========

	/** Ambient sound loop for this biome */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Audio")
	TObjectPtr<USoundBase> AmbientSoundLoop;

	/** Volume of the ambient sound loop (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome|Audio", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AmbientSoundVolume = 0.5f;
};
