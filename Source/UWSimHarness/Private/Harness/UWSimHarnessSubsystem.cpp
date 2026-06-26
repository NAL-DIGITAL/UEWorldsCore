// Copyright NALWorlds Team. All Rights Reserved.

#include "Harness/UWSimHarnessSubsystem.h"
#include "Engine/World.h"

// ---------------------------------------------------------------------------
// UWorldSubsystem overrides
// ---------------------------------------------------------------------------

bool UUWSimHarnessSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return true;
}

bool UUWSimHarnessSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game
		|| WorldType == EWorldType::PIE
		|| WorldType == EWorldType::GamePreview;
}

// ---------------------------------------------------------------------------
// Run lifecycle
// ---------------------------------------------------------------------------

void UUWSimHarnessSubsystem::BeginRun(const FUWSimScenarioConfig& Config)
{
	CurrentConfig = Config;
	Rng = FRandomStream(Config.Seed);
	SimHours = 0.f;
	Tick = 0;
	Seq = 0;
	AgentRegistry.Reset();
	AgentIds.Reset();

	if (Scenario.GetInterface())
	{
		TArray<FName> OutAgentIds;
		Scenario->BuildScenario(GetWorld(), Config, OutAgentIds);
		for (const FName& Id : OutAgentIds)
		{
			if (!AgentIds.Contains(Id))
			{
				AgentIds.Add(Id);
			}
		}
	}
}

void UUWSimHarnessSubsystem::Step()
{
	SimHours += CurrentConfig.StepHours;
	++Tick;

	AdvanceSystems(CurrentConfig.StepHours);

	if (CurrentConfig.MetricSampleEveryNSteps > 0 && Tick % CurrentConfig.MetricSampleEveryNSteps == 0)
	{
		FUWSimMetrics Metrics;
		Metrics.SimHours = SimHours;
		Metrics.Tick = Tick;
		BroadcastOnTick(Metrics);
	}
}

void UUWSimHarnessSubsystem::RunFor()
{
	if (CurrentConfig.StepHours <= 0.f)
	{
		return;
	}

	const int32 TargetTicks = FMath::Max(0, FMath::RoundToInt(CurrentConfig.TotalHours / CurrentConfig.StepHours));
	while (Tick < TargetTicks)
	{
		Step();
	}
}

void UUWSimHarnessSubsystem::EndRun()
{
	FlushAllSinks();

	for (auto& Pair : AgentRegistry)
	{
		if (Pair.Value.Get() && IsValid(Pair.Value.Get()))
		{
			Pair.Value->Destroy();
		}
	}

	AgentRegistry.Reset();
	AgentIds.Reset();

	// Release sink registrations so dangling raw pointers cannot be dereferenced on reuse.
	RawSinks.Reset();
	UObjectSinks.Reset();
}

// ---------------------------------------------------------------------------
// Sink registration
// ---------------------------------------------------------------------------

void UUWSimHarnessSubsystem::RegisterSinkRaw(IUWSimEventSink* Sink)
{
	if (Sink)
	{
		RawSinks.Add(Sink);
	}
}

void UUWSimHarnessSubsystem::RegisterSink(TScriptInterface<IUWSimEventSink> Sink)
{
	if (Sink.GetInterface())
	{
		UObjectSinks.Add(Sink);
	}
}

void UUWSimHarnessSubsystem::RegisterDetector(TScriptInterface<IUWSituationDetector> Detector)
{
	if (Detector.GetInterface())
	{
		Detectors.Add(Detector);
	}
}

void UUWSimHarnessSubsystem::SetScenario(TScriptInterface<IUWSimScenario> InScenario)
{
	Scenario = InScenario;
}

// ---------------------------------------------------------------------------
// Agent registry
// ---------------------------------------------------------------------------

void UUWSimHarnessSubsystem::RegisterAgent(FName AgentId, AActor* Actor)
{
	if (!AgentId.IsNone() && Actor)
	{
		AgentRegistry.Add(AgentId, Actor);
		if (!AgentIds.Contains(AgentId))
		{
			AgentIds.Add(AgentId);
		}
	}
}

AActor* UUWSimHarnessSubsystem::ResolveAgent(FName AgentId) const
{
	const TObjectPtr<AActor>* Found = AgentRegistry.Find(AgentId);
	return Found ? Found->Get() : nullptr;
}

// ---------------------------------------------------------------------------
// Randomness
// ---------------------------------------------------------------------------

int32 UUWSimHarnessSubsystem::RandRange(int32 Min, int32 Max)
{
	return Rng.RandRange(Min, Max);
}

float UUWSimHarnessSubsystem::RandFloat()
{
	return Rng.FRand();
}

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

void UUWSimHarnessSubsystem::AdvanceSystems(float InStepHours)
{
	// Task 5 will implement substrate ticking here (needs/emotions/GOAP).
}

void UUWSimHarnessSubsystem::BroadcastOnTick(const FUWSimMetrics& Metrics)
{
	for (IUWSimEventSink* Sink : RawSinks)
	{
		Sink->OnTick(Metrics);
	}
	for (TScriptInterface<IUWSimEventSink>& Sink : UObjectSinks)
	{
		if (Sink.GetInterface())
		{
			Sink->OnTick(Metrics);
		}
	}
}

void UUWSimHarnessSubsystem::BroadcastOnEvent(const FUWSimEvent& Event)
{
	for (IUWSimEventSink* Sink : RawSinks)
	{
		Sink->OnEvent(Event);
	}
	for (TScriptInterface<IUWSimEventSink>& Sink : UObjectSinks)
	{
		if (Sink.GetInterface())
		{
			Sink->OnEvent(Event);
		}
	}
}

void UUWSimHarnessSubsystem::BroadcastOnSituation(const FUWSimSituation& Situation)
{
	OnSituationDetected.Broadcast(Situation);

	for (IUWSimEventSink* Sink : RawSinks)
	{
		Sink->OnSituation(Situation);
	}
	for (TScriptInterface<IUWSimEventSink>& Sink : UObjectSinks)
	{
		if (Sink.GetInterface())
		{
			Sink->OnSituation(Situation);
		}
	}
}

void UUWSimHarnessSubsystem::FlushAllSinks()
{
	for (IUWSimEventSink* Sink : RawSinks)
	{
		Sink->Flush();
	}
	for (TScriptInterface<IUWSimEventSink>& Sink : UObjectSinks)
	{
		if (Sink.GetInterface())
		{
			Sink->Flush();
		}
	}
}
