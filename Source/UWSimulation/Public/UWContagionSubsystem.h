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

protected:
	/** Periodic tick: propagation + decay. */
	void TickContagion();

	/** Try to spread a carrier's payload to neighbours within transmission radius. */
	void DoSpatialSpread(UUWContagionComponent* Carrier, const FUWContagionDef& Def);

private:
	UPROPERTY()
	TArray<TWeakObjectPtr<UUWContagionComponent>> RegisteredComponents;

	UPROPERTY()
	TMap<FGameplayTag, FUWContagionDef> ContagionRegistry;

	FTimerHandle TickTimer;

	/** Tick interval: 1 Hz. */
	static constexpr float TickIntervalSec = 1.0f;
};
