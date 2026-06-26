// Copyright NALWorlds Team. All Rights Reserved.
//
// Data types for UWEcoSim — Lotka-Volterra ecology with biome carrying capacity.
// Veloren rtsim-style chunked population simulation.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "UWEcoSimTypes.generated.h"

// =============================================================================
// FUWSpeciesDef — defines a species' growth/death rates and habitat preferences.
// =============================================================================
USTRUCT(BlueprintType)
struct UWECOSIM_API FUWSpeciesDef : public FTableRowBase
{
	GENERATED_BODY()

	/** Species identity — UW.Species.Wolf, UW.Species.Deer, etc. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	FGameplayTag SpeciesTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	FText DisplayName;

	/** Intrinsic per-capita growth rate (per game day). For prey: positive. For predators: usually negative (decay without food). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	float GrowthRate = 0.5f;

	/** Death rate (per game day). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	float DeathRate = 0.1f;

	/** Habitat preference: which biome tags multiply carrying capacity. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	TMap<FGameplayTag, float> HabitatPreference;

	/** Base carrying capacity per chunk (modified by habitat preference). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Species")
	float BaseCarryingCapacity = 100.f;
};

// =============================================================================
// FUWPredatorPreyPair — defines a predation interaction between two species.
// =============================================================================
USTRUCT(BlueprintType)
struct UWECOSIM_API FUWPredatorPreyPair : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PredatorPrey")
	FGameplayTag PredatorTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PredatorPrey")
	FGameplayTag PreyTag;

	/** Predation rate: predator kills per encounter (per game day per predator per prey). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PredatorPrey")
	float PredationRate = 0.01f;

	/** Conversion: how many predator population units per consumed prey. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PredatorPrey")
	float ConversionRate = 0.02f;
};

// =============================================================================
// FUWChunkPopulation — population state for a single chunk.
//   Parallel arrays Species/Population to avoid TMap in serialization / replication.
// =============================================================================
USTRUCT(BlueprintType)
struct UWECOSIM_API FUWChunkPopulation
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Chunk")
	FIntVector ChunkCoord = FIntVector::ZeroValue;

	UPROPERTY(BlueprintReadOnly, Category = "Chunk")
	FGameplayTag BiomeTag;

	/** Parallel arrays: species tag and corresponding population count. */
	UPROPERTY(BlueprintReadOnly, Category = "Chunk")
	TArray<FGameplayTag> Species;

	UPROPERTY(BlueprintReadOnly, Category = "Chunk")
	TArray<float> Population;
};
