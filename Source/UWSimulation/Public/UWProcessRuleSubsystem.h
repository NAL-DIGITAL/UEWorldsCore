// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWProcessRuleSubsystem — value-over-time engine for the universal simulation layer.
// Drives any attribute that changes monotonically with optional environmental modifiers.
// See docs/architecture/universal-simulation-architecture.md section 6.1.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWSimulationTypes.h"
#include "UWProcessRuleSubsystem.generated.h"

class UDataTable;
class UUWProcessComponent;

/**
 * World subsystem that ticks all registered UUWProcessComponent instances
 * at 2 Hz, applying time-based deltas computed from FUWProcessDef rules.
 *
 * Server-authoritative: ticking is gated on HasAuthority() of the world.
 */
UCLASS()
class UWSIMULATION_API UUWProcessRuleSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	//~ Begin USubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem

	/** Register a component to be ticked by this subsystem. */
	void RegisterComponent(UUWProcessComponent* Component);

	/** Unregister a component. Safe to call on destruction. */
	void UnregisterComponent(UUWProcessComponent* Component);

	/** Load processes from a DataTable. Rows must be FUWProcessDef. */
	UFUNCTION(BlueprintCallable, Category = "Process")
	void LoadProcessesFromTable(UDataTable* ProcessTable);

	/** Get a process definition by tag. Returns true if found. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Process")
	bool FindProcess(FGameplayTag ProcessTag, FUWProcessDef& OutDef) const;

protected:
	/** Tick at 2 Hz — walks registered components, applies deltas. */
	void TickProcesses();

	/** Compute rate multiplier for a process given owner tags and current temperature. */
	float ComputeRateMultiplier(const FUWProcessDef& Def, const FGameplayTagContainer& OwnerTags, float TemperatureC) const;

	/** Query temperature at world location via ThermoForge (optional). Returns 20.0f if unavailable. */
	float QueryTemperatureAt(const FVector& Location) const;

	/** Apply a transition event for a finished process on a component. */
	void HandleTransition(UUWProcessComponent* Component, const FUWProcessDef& Def);

private:
	/** Weak refs to registered components — auto-skipped if destroyed. */
	UPROPERTY()
	TArray<TWeakObjectPtr<UUWProcessComponent>> RegisteredComponents;

	/** Registry of all loaded process definitions, keyed by ProcessTag. */
	UPROPERTY()
	TMap<FGameplayTag, FUWProcessDef> ProcessRegistry;

	/** Timer handle for the 2 Hz tick. */
	FTimerHandle TickTimer;

	/** Tick interval: 2 Hz. */
	static constexpr float TickIntervalSec = 0.5f;
};
