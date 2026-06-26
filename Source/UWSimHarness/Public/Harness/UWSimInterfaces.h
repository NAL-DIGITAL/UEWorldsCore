// Copyright NALWorlds Team. All Rights Reserved.
//
// Extension-seam interfaces for the headless emergent-simulation harness.
// Three orthogonal seams:
//   IUWSimScenario       — populates agents and initial world state
//   IUWSimEventSink      — receives events, situations, and tick metrics
//   IUWSituationDetector — recognises emergent narrative moments from raw events
//
// Implement these on any UObject to plug custom scenarios, recorders,
// detectors, or LLM probes into the harness without modifying core code.
// See docs/architecture/universal-simulation-architecture.md.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Harness/UWSimHarnessTypes.h"
#include "UWSimInterfaces.generated.h"

// =============================================================================
// IUWSimScenario — scenario factory / world-population extension point
// =============================================================================
UINTERFACE(MinimalAPI)
class UUWSimScenario : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implement to define a named scenario that populates agents and initial
 * world state before the harness begins ticking.
 * Register instances with UUWSimHarnessSubsystem::RegisterScenario().
 */
class UWSIMHARNESS_API IUWSimScenario
{
	GENERATED_BODY()
public:
	/**
	 * Called once before the harness first ticks.
	 * Spawn agents, place objects, and fill OutAgentIds with every agent id
	 * that the harness should track.
	 */
	virtual void BuildScenario(UWorld* World, const FUWSimScenarioConfig& Config, TArray<FName>& OutAgentIds) = 0;

	/** Stable id matching FUWSimScenarioConfig::ScenarioId. */
	virtual FName GetScenarioId() const = 0;
};

// =============================================================================
// IUWSimEventSink — telemetry / recording extension point
// =============================================================================
UINTERFACE(MinimalAPI)
class UUWSimEventSink : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implement to receive a stream of harness observations.
 * Multiple sinks can be registered; each receives every event.
 * Common uses: CSV recorder, LLM context injector, regression detector.
 */
class UWSIMHARNESS_API IUWSimEventSink
{
	GENERATED_BODY()
public:
	/** Called for every atomic event emitted during a step. */
	virtual void OnEvent(const FUWSimEvent& Event) = 0;

	/** Called when a detector promotes a cluster of events into a situation. */
	virtual void OnSituation(const FUWSimSituation& Situation) = 0;

	/** Called every MetricSampleEveryNSteps steps with aggregate health metrics. */
	virtual void OnTick(const FUWSimMetrics& Metrics) = 0;

	/** Called after the harness run completes. Flush buffers / close files here. */
	virtual void Flush() = 0;
};

// =============================================================================
// IUWSituationDetector — emergent narrative detection extension point
// =============================================================================
UINTERFACE(MinimalAPI)
class UUWSituationDetector : public UInterface
{
	GENERATED_BODY()
};

/**
 * Implement to recognise emergent narrative situations from a window of
 * recent events and the current agent snapshot array.
 * Detectors run after every step; results are routed to all registered sinks.
 */
class UWSIMHARNESS_API IUWSituationDetector
{
	GENERATED_BODY()
public:
	/**
	 * Examine RecentEvents and Agents and append any detected situations to Out.
	 * Must be deterministic given the same inputs (no RNG side-effects).
	 */
	virtual void Detect(float SimHours, const TArray<FUWSimEvent>& RecentEvents,
		const TArray<FUWSimAgentSnapshot>& Agents, TArray<FUWSimSituation>& Out) = 0;
};
