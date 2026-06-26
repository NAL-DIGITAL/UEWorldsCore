// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWContagionSubsystem — payload propagation engine for the universal simulation layer.
// One subsystem covers diseases, rumors, fire, ideologies, technologies, emotional contagion.
// See docs/architecture/universal-simulation-architecture.md section 6.2.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWSimulationTypes.h"
#include "UWContagionSubsystem.generated.h"

class UDataTable;
class UUWContagionComponent;

/**
 * World subsystem that propagates payloads (FUWContagionDef) between
 * registered UUWContagionComponent instances at 1 Hz.
 *
 * v1 uses an O(N^2) carrier-to-neighbour loop. Phase 2 will replace this
 * with a Mass spatial hash. Server-authoritative.
 */
UCLASS()
class UWSIMULATION_API UUWContagionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	//~ Begin USubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem

	void RegisterComponent(UUWContagionComponent* Component);
	void UnregisterComponent(UUWContagionComponent* Component);

	/** Load contagion definitions from a DataTable. Rows must be FUWContagionDef. */
	UFUNCTION(BlueprintCallable, Category = "Contagion")
	void LoadContagionsFromTable(UDataTable* ContagionTable);

	/** Get a contagion definition by payload tag. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Contagion")
	bool FindContagion(FGameplayTag PayloadTag, FUWContagionDef& OutDef) const;

	/** Seed a contagion at a world location (e.g., outbreak / fire start). */
	UFUNCTION(BlueprintCallable, Category = "Contagion")
	void IgniteContagion(FGameplayTag PayloadTag, const FVector& Origin, float InitialStrength = 1.0f);

	/**
	 * Seed the deterministic random stream used by the explicit-advance path.
	 * MUST be called before AdvanceDeterministic for reproducible spread rolls.
	 */
	UFUNCTION(BlueprintCallable, Category = "Contagion")
	void SeedDeterministic(int32 Seed) { DetRng = FRandomStream(Seed); }

	/**
	 * Explicit, deterministic step for the seeded sim harness. Runs the SAME
	 * propagation+decay core as the 1 Hz self-tick timer, but for a caller-supplied
	 * DeltaHours and using the seeded FRandomStream for transmission rolls instead of
	 * FMath::FRand(). Pure function of (DeltaHours, seed, world state). No wall-clock.
	 */
	UFUNCTION(BlueprintCallable, Category = "Contagion")
	void AdvanceDeterministic(float DeltaHours)
	{
		if (DeltaHours <= 0.f) { return; }
		RunContagionStep(DeltaHours, &DetRng);
	}

protected:
	/** Periodic tick: propagation + decay. Delegates to RunContagionStep (timer path). */
	void TickContagion();

	/**
	 * Propagation + decay core. HoursDelta is the explicit timestep. When DetRng is
	 * null (timer path) transmission rolls use FMath::FRand() — byte-for-byte the
	 * original behaviour; when non-null (explicit-advance path) they use the seeded
	 * stream for reproducibility.
	 */
	void RunContagionStep(float HoursDelta, FRandomStream* InDetRng);

	/** Try to spread a carrier's payload to neighbours within transmission radius. */
	void DoSpatialSpread(UUWContagionComponent* Carrier, const FUWContagionDef& Def, FRandomStream* InDetRng = nullptr);

private:
	UPROPERTY()
	TArray<TWeakObjectPtr<UUWContagionComponent>> RegisteredComponents;

	UPROPERTY()
	TMap<FGameplayTag, FUWContagionDef> ContagionRegistry;

	FTimerHandle TickTimer;

	/** Deterministic stream for the explicit-advance path (seeded via SeedDeterministic). */
	FRandomStream DetRng;

	/** Tick interval: 1 Hz. */
	static constexpr float TickIntervalSec = 1.0f;
};
