// Copyright NALWorlds Team. All Rights Reserved.
//
// UWEcoSimSubsystem — server-authoritative Lotka-Volterra ecology simulation.
// Veloren rtsim-style: each chunk holds populations of species; predator-prey
// + logistic growth + biome-based carrying capacity drives population dynamics.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWEcoSimTypes.h"
#include "UWEcoSimSubsystem.generated.h"

class UDataTable;

UCLASS()
class UWECOSIM_API UUWEcoSimSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Load species definitions from a DataTable. Rows must be FUWSpeciesDef. */
	UFUNCTION(BlueprintCallable, Category = "EcoSim")
	void LoadSpeciesFromTable(UDataTable* SpeciesTable);

	/** Load predator-prey pairs from a DataTable. Rows must be FUWPredatorPreyPair. */
	UFUNCTION(BlueprintCallable, Category = "EcoSim")
	void LoadPredatorPreyFromTable(UDataTable* PredatorPreyTable);

	/** Seed a chunk with a population. Creates the chunk if it does not exist. */
	UFUNCTION(BlueprintCallable, Category = "EcoSim")
	void SeedChunk(FIntVector ChunkCoord, FGameplayTag BiomeTag, FGameplayTag SpeciesTag, float InitialCount);

	/** Query chunk population for a specific species. Returns 0 if not present. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "EcoSim")
	float GetPopulation(FIntVector ChunkCoord, FGameplayTag SpeciesTag) const;

	/** Get a copy of all populated chunks (for inspection / save / UI). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "EcoSim")
	void GetAllChunks(TArray<FUWChunkPopulation>& OutChunks) const;

	/** Add or subtract population from a chunk (e.g. player kills a wolf -> Delta = -1). */
	UFUNCTION(BlueprintCallable, Category = "EcoSim")
	void ModifyPopulation(FIntVector ChunkCoord, FGameplayTag SpeciesTag, float Delta);

	/** Hours of game time per real second. Default: 1 game hour per 60 real seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "EcoSim")
	float GameHoursPerRealSec = 1.0f / 60.0f;

	/** Tick interval (real seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "EcoSim")
	float TickIntervalSec = 5.0f;

protected:
	/** Timer callback. Runs Lotka-Volterra integration across all chunks. */
	void TickEcology();

	/** Integrate one chunk forward by DeltaGameDays of game time. */
	void IntegrateChunk(FUWChunkPopulation& Chunk, float DeltaGameDays);

	/** Apply habitat preference multiplier to a species' base carrying capacity for a biome. */
	float ComputeCarryingCapacity(const FUWSpeciesDef& Def, const FGameplayTag& BiomeTag) const;

	/** Lookup helper: find population index within a chunk for a species. -1 if not found. */
	int32 FindSpeciesIndex(const FUWChunkPopulation& Chunk, const FGameplayTag& SpeciesTag) const;

	/** Helpers — server-only guard. */
	bool IsServerAuthority() const;

private:
	UPROPERTY()
	TArray<FUWChunkPopulation> Chunks;

	UPROPERTY()
	TMap<FGameplayTag, FUWSpeciesDef> SpeciesRegistry;

	UPROPERTY()
	TArray<FUWPredatorPreyPair> PredatorPreyPairs;

	FTimerHandle TickTimer;

	static constexpr float MaxPopulationClamp = 10000.f;
};
