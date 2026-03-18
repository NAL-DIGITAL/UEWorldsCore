// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWBiomeSubsystem.generated.h"

class AUWBiomeVolume;
class UUWBiomeData;
class APlayerController;
class UUWCalendarSubsystem;
class AUWDayNightCycle;

DECLARE_LOG_CATEGORY_EXTERN(LogUWBiome, Log, All);

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnPlayerBiomeChanged, APlayerController*, PC, UUWBiomeData*, OldBiome, UUWBiomeData*, NewBiome);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnBiomeWeatherSelected, FGameplayTag, BiomeTag, FGameplayTag, WeatherTag);

/**
 * UUWBiomeSubsystem — World subsystem that manages biome regions and applies their effects.
 *
 * Tracks registered AUWBiomeVolume actors, resolves which biome a location belongs to
 * (priority-based with blend weights for smooth transitions), computes location-based
 * temperature (accounting for biome base, season, and time-of-day), selects weighted
 * weather per biome, and tracks player biome changes for gameplay modifier application.
 *
 * Uses a timer-based update rather than tick (configurable interval, default 0.5s).
 */
UCLASS()
class UWENVIRONMENT_API UUWBiomeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== UWorldSubsystem ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ========== Configuration ==========

	/** How often (in seconds) to re-evaluate which biome each player is in */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Biome", meta = (ClampMin = "0.05"))
	float UpdateInterval = 0.5f;

	// ========== Registration ==========

	/** Register a biome volume (called by AUWBiomeVolume::BeginPlay) */
	void RegisterBiome(AUWBiomeVolume* InVolume);

	/** Unregister a biome volume (called by AUWBiomeVolume::EndPlay) */
	void UnregisterBiome(AUWBiomeVolume* InVolume);

	// ========== Queries ==========

	/**
	 * Get the biome data at a world location.
	 * Returns the highest-priority biome whose volume contains the location.
	 * Falls back to the default biome if no volume contains the location.
	 * Returns nullptr only if no biomes are registered at all.
	 */
	UFUNCTION(BlueprintPure, Category = "UW Biome")
	UUWBiomeData* GetBiomeAtLocation(const FVector& InLocation) const;

	/** Get the biome tag at a world location (convenience wrapper) */
	UFUNCTION(BlueprintPure, Category = "UW Biome")
	FGameplayTag GetBiomeTagAtLocation(const FVector& InLocation) const;

	/**
	 * Get all overlapping biomes at a location with their blend weights.
	 * Returns biomes sorted by priority (highest first).
	 * OutWeights has the same length as the return array.
	 * Useful for smooth visual/audio transitions between biomes.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Biome")
	TArray<UUWBiomeData*> GetBlendedBiomesAtLocation(const FVector& InLocation, TArray<float>& OutWeights) const;

	/**
	 * Get the temperature at a world location in Celsius.
	 * Accounts for biome base temperature, seasonal modifier, and time-of-day modifier.
	 */
	UFUNCTION(BlueprintPure, Category = "UW Biome")
	float GetTemperatureAtLocation(const FVector& InLocation) const;

	/**
	 * Select a random weather type for a biome based on its weighted probabilities.
	 * Returns an empty tag if the biome has no weather probabilities configured.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Biome")
	FGameplayTag SelectWeatherForBiome(const UUWBiomeData* InBiomeData) const;

	/** Get all currently registered biome volumes */
	UFUNCTION(BlueprintPure, Category = "UW Biome")
	TArray<AUWBiomeVolume*> GetRegisteredBiomes() const;

	/** Get the number of registered biome volumes */
	UFUNCTION(BlueprintPure, Category = "UW Biome")
	int32 GetBiomeCount() const { return RegisteredBiomes.Num(); }

	// ========== Events ==========

	/** Fired when a player enters a different biome */
	UPROPERTY(BlueprintAssignable, Category = "UW Biome|Events")
	FOnPlayerBiomeChanged OnPlayerBiomeChanged;

	/** Fired when weather is selected for a biome (e.g. by external systems calling SelectWeatherForBiome) */
	UPROPERTY(BlueprintAssignable, Category = "UW Biome|Events")
	FOnBiomeWeatherSelected OnBiomeWeatherSelected;

private:
	/** All registered biome volumes (weak pointers to handle actor destruction) */
	UPROPERTY()
	TArray<TWeakObjectPtr<AUWBiomeVolume>> RegisteredBiomes;

	/** Per-player tracking of their current biome */
	TMap<TWeakObjectPtr<APlayerController>, TWeakObjectPtr<UUWBiomeData>> PlayerBiomeMap;

	/** Timer handle for the periodic update */
	FTimerHandle UpdateTimerHandle;

	/** Cached reference to the calendar subsystem (for season queries) */
	UPROPERTY()
	TWeakObjectPtr<UUWCalendarSubsystem> CachedCalendarSubsystem;

	/** Cached reference to the day-night cycle actor (for time-of-day queries) */
	UPROPERTY()
	TWeakObjectPtr<AUWDayNightCycle> CachedDayNightCycle;

	/** Whether we have searched for sibling subsystems/actors yet */
	bool bCachesInitialized = false;

	/** Periodic timer callback to update player biomes */
	void UpdatePlayerBiomes();

	/** Ensure cached references to calendar subsystem and day-night cycle are valid */
	void EnsureCaches();

	/** Get the default biome (bIsDefaultBiome = true), or nullptr if none */
	AUWBiomeVolume* GetDefaultBiomeVolume() const;

	/**
	 * Get the seasonal temperature modifier in Celsius.
	 * Spring: +0, Summer: +variance, Autumn: +0, Winter: -variance.
	 * Smoothly interpolated.
	 */
	float GetSeasonalTemperatureModifier(float InVariance) const;

	/**
	 * Get the time-of-day temperature modifier in Celsius.
	 * Noon is warmest (+5), midnight is coldest (-5), dawn/dusk ~0.
	 */
	float GetTimeOfDayTemperatureModifier() const;

	/** Clean up stale weak pointers from the RegisteredBiomes array */
	void PurgeStaleEntries();
};
