// Copyright NALWorlds Team. All Rights Reserved.
// UUWSimHarnessSubsystem — seeded-clock, fixed-step simulation harness.
// See docs/architecture/universal-simulation-architecture.md.

#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Harness/UWSimHarnessTypes.h"
#include "Harness/UWSimInterfaces.h"
#include "UWSimHarnessSubsystem.generated.h"

class UUWThermalMaterialComponent;

DECLARE_MULTICAST_DELEGATE_OneParam(FUWOnSituation, const FUWSimSituation&);

UCLASS()
class UWSIMHARNESS_API UUWSimHarnessSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	// UWorldSubsystem
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// Run lifecycle
	void BeginRun(const FUWSimScenarioConfig& Config);
	void Step();
	void RunFor();
	void EndRun();

	// Sink registration — two paths, documented:
	// Path A: plain C++ sinks (FUWJsonlSink, future ring-buffer). Not GC-tracked; caller owns lifetime.
	// Lifetime contract: sinks are consumed by one run and released on EndRun. The harness does NOT
	// own raw-sink lifetime — the caller must keep the sink alive until EndRun completes. Re-register
	// before each subsequent run.
	void RegisterSinkRaw(IUWSimEventSink* Sink);
	// Path B: UObject-based sinks. Held via TScriptInterface for GC safety.
	// Lifetime contract: sinks are consumed by one run and released on EndRun. Re-register before
	// each subsequent run.
	void RegisterSink(TScriptInterface<IUWSimEventSink> Sink);

	void RegisterDetector(TScriptInterface<IUWSituationDetector> Detector);
	void SetScenario(TScriptInterface<IUWSimScenario> InScenario);

	// Agent registry — populated by scenario during BuildScenario
	void RegisterAgent(FName AgentId, AActor* Actor);
	AActor* ResolveAgent(FName AgentId) const;  // Task 4 uses this
	const TArray<FName>& GetAgentIds() const { return AgentIds; }

	/**
	 * Register a thermal-material component (e.g. on a non-agent crate) so the
	 * harness drives it via UUWThermalMaterialComponent::AdvanceDeterministic each
	 * step. The component's own self-tick timer never fires headless, so this is the
	 * sole driver. Order is gather-order (deterministic). Cleared on EndRun.
	 */
	void TrackThermalComponent(UUWThermalMaterialComponent* Comp);

	// Randomness — ONLY source. Never call FMath::Rand/FRand anywhere in harness.
	int32 RandRange(int32 Min, int32 Max);
	float RandFloat();

	// Getters
	float GetSimHours() const { return SimHours; }
	int32 GetTick() const { return Tick; }

	// Situation delegate
	FUWOnSituation OnSituationDetected;

private:
	FUWSimScenarioConfig CurrentConfig;
	FRandomStream Rng;
	float SimHours = 0.f;
	int32 Tick = 0;
	int32 Seq = 0;

	// Path A: plain C++ sinks (raw pointers, caller manages lifetime)
	TArray<IUWSimEventSink*> RawSinks;
	// Path B: UObject sinks (GC-tracked)
	TArray<TScriptInterface<IUWSimEventSink>> UObjectSinks;

	TArray<TScriptInterface<IUWSituationDetector>> Detectors;
	TScriptInterface<IUWSimScenario> Scenario;

	// Agent registry owned by subsystem
	TMap<FName, TObjectPtr<AActor>> AgentRegistry;
	TArray<FName> AgentIds;

	// Non-agent thermal components the harness drives explicitly each step.
	TArray<TWeakObjectPtr<UUWThermalMaterialComponent>> TrackedThermalComps;

	// Drives substrate + cognition systems in a fixed, deterministic order each step.
	void AdvanceSystems(float InStepHours);

	// Per-step substrate drivers, invoked by AdvanceSystems in the documented order.
	// Each takes an EXPLICIT timestep (StepHours) — never world delta-time.
	void AdvanceThermal(float InStepHours);      // (1) material thermal transitions
	void AdvanceNeeds(float InStepHours);       // (2) needs value-over-time → GAS attributes
	void AdvanceEmotions(float InStepHours);     // (5) emotion decay
	void AdvanceMemory(float InStepHours);       // (6) episodic memory decay
	void SyncAgentPlanners(float InStepHours);   // (8) per-agent GOAP state sync

	// Fill Seq/SimHours then broadcast a single FUWSimEvent to all sinks.
	void EmitSimEvent(const FGameplayTag& EventTag, FName PrimaryActor, const FVector& Location);

	void BroadcastOnTick(const FUWSimMetrics& Metrics);
	void BroadcastOnEvent(const FUWSimEvent& Event);
	void BroadcastOnSituation(const FUWSimSituation& Situation);
	void FlushAllSinks();
};
