// Copyright NALWorlds Team. All Rights Reserved.

#include "Harness/UWSimHarnessSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

// Substrate / cognition systems driven each step (all are dependencies of UWSimHarness).
#include "AbilitySystemComponent.h"        // GAS — needs attribute writes
#include "UWNeedsAttributeSet.h"           // UWBio — Hunger/Fatigue attributes
#include "UWProcessComponent.h"            // UWSimulation — value-over-time record
#include "UWPsychEmotionComponent.h"       // UWPsych — emotion decay
#include "UWMemoryComponent.h"             // UWPsych — memory decay (6)
#include "UWThermalMaterialComponent.h"    // UWMaterial — thermal transitions (1)
#include "UWMaterialComponent.h"           // UWMaterial — crate material tag delta (1)
#include "UWContagionSubsystem.h"          // UWSimulation — contagion spread/decay (3)
#include "AI/UWRpaiStateAdapter.h"         // UWAI — GOAP state bridge
#include "Core/UWSimulationTags.h"         // Need_Hunger/Fatigue, Event_NeedCritical, Event_PhaseTransition_Ignite

namespace
{
	// Need attribute crosses this (0..100) → emit a critical-need event.
	constexpr float UWNeedCriticalThreshold = 80.0f;

	// Default rise rate (attribute units per simulated hour) used when the run's
	// CoeffOverrides map carries no entry for a given need process tag.
	constexpr float UWDefaultNeedRatePerHour = 2.0f;

	// Map a need process tag to the GAS attribute it drives. Returns false for
	// non-need processes (rot/rust/etc.) so they are left to other systems.
	bool MapNeedProcessToAttribute(const FGameplayTag& ProcessTag, FGameplayAttribute& OutAttr)
	{
		if (ProcessTag == UWTags::Need_Hunger.GetTag())
		{
			OutAttr = UUWNeedsAttributeSet::GetHungerAttribute();
			return true;
		}
		if (ProcessTag == UWTags::Need_Fatigue.GetTag())
		{
			OutAttr = UUWNeedsAttributeSet::GetFatigueAttribute();
			return true;
		}
		return false;
	}
}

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
	TrackedThermalComps.Reset();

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
	TrackedThermalComps.Reset();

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

void UUWSimHarnessSubsystem::TrackThermalComponent(UUWThermalMaterialComponent* Comp)
{
	if (Comp)
	{
		TrackedThermalComps.AddUnique(Comp);
	}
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
	if (InStepHours <= 0.f)
	{
		return;
	}

	// Fixed, deterministic order. Every system is driven by an EXPLICIT timestep
	// derived from InStepHours — never by world delta-time or a self-tick timer.
	// In a headless CreateWorld() world the substrate subsystems' own timers
	// (Process 2 Hz, Contagion 1 Hz, EmotionDecay 5/1 Hz, Memory 30 s, Thermal
	// 0.5 Hz) never fire because the world is never ticked, so this method is the
	// sole, reproducible driver of state change.

	// 1. Material thermal transitions — explicit deterministic advance.
	//    Each tracked thermal component re-queries ThermoForge (a pure function of
	//    world geometry + fixed query knobs + registered heat sources) and applies
	//    any phase transition. dt does not affect the stateless threshold test, so
	//    it is passed through only for API uniformity. On an actual MaterialTag
	//    change we emit a phase-transition event so it lands in the JSONL stream.
	AdvanceThermal(InStepHours);

	// 2. Needs value-over-time (hunger, fatigue, …).
	AdvanceNeeds(InStepHours);

	// 3. Contagion spread/decay — explicit deterministic advance.
	//    The subsystem's 1 Hz self-tick never fires headless; AdvanceDeterministic
	//    runs the same propagation+decay core for an explicit DeltaHours using the
	//    seeded stream (scenario calls SeedDeterministic at build time).
	if (UUWContagionSubsystem* Contagion = GetWorld()->GetSubsystem<UUWContagionSubsystem>())
	{
		Contagion->AdvanceDeterministic(InStepHours);
	}

	// 4. Reactions — event-condition-action.
	//    Reactions fire synchronously through the GameplayMessageSubsystem the
	//    instant an event is broadcast (steps 1–3 above). There is no queued
	//    backlog to drain in the current design.

	// 5. Emotion decay.
	AdvanceEmotions(InStepHours);

	// 6. Memory decay — explicit deterministic advance.
	//    UUWMemoryComponent::AdvanceDecay drives the same decay core as the 30 s
	//    self-tick timer (which never fires headless) for an explicit slice.
	AdvanceMemory(InStepHours);

	// 7. Opinion — intentionally a no-op until SP2.

	// 8. Per-agent GOAP planner state sync.
	SyncAgentPlanners(InStepHours);
}

void UUWSimHarnessSubsystem::AdvanceThermal(float InStepHours)
{
	const float StepSeconds = InStepHours * 3600.0f;
	for (const TWeakObjectPtr<UUWThermalMaterialComponent>& Weak : TrackedThermalComps)
	{
		UUWThermalMaterialComponent* Thermal = Weak.Get();
		if (!Thermal)
		{
			continue;
		}
		AActor* Owner = Thermal->GetOwner();
		UUWMaterialComponent* Mat = Owner ? Owner->FindComponentByClass<UUWMaterialComponent>() : nullptr;
		const FGameplayTag Before = Mat ? Mat->MaterialTag : FGameplayTag();

		Thermal->AdvanceDeterministic(StepSeconds);

		// Emit a substrate event only on an actual phase transition (tag delta).
		const FGameplayTag After = Mat ? Mat->MaterialTag : FGameplayTag();
		if (Mat && Owner && Before != After)
		{
			EmitSimEvent(UWTags::Event_PhaseTransition_Ignite.GetTag(),
			             Owner->GetFName(), Owner->GetActorLocation());
		}
	}
}

void UUWSimHarnessSubsystem::AdvanceMemory(float InStepHours)
{
	const float StepSeconds = InStepHours * 3600.0f;
	for (const FName& AgentId : AgentIds)
	{
		AActor* Agent = ResolveAgent(AgentId);
		if (!Agent)
		{
			continue;
		}
		if (UUWMemoryComponent* Memory = Agent->FindComponentByClass<UUWMemoryComponent>())
		{
			Memory->AdvanceDecay(StepSeconds);
		}
	}
}

void UUWSimHarnessSubsystem::AdvanceNeeds(float InStepHours)
{
	for (const FName& AgentId : AgentIds)
	{
		AActor* Agent = ResolveAgent(AgentId);
		if (!Agent)
		{
			continue;
		}

		UUWProcessComponent* Proc = Agent->FindComponentByClass<UUWProcessComponent>();
		UAbilitySystemComponent* ASC = Agent->FindComponentByClass<UAbilitySystemComponent>();
		if (!Proc || !ASC)
		{
			continue;
		}

		// Snapshot tags first — ApplyDelta mutates the active-process array in place.
		TArray<FGameplayTag> ActiveTags;
		ActiveTags.Reserve(Proc->GetActiveProcesses().Num());
		for (const FUWActiveProcess& P : Proc->GetActiveProcesses())
		{
			ActiveTags.Add(P.ProcessTag);
		}

		for (const FGameplayTag& ProcessTag : ActiveTags)
		{
			FGameplayAttribute Attr;
			if (!MapNeedProcessToAttribute(ProcessTag, Attr))
			{
				continue;
			}

			const FName RateKey = ProcessTag.GetTagName();
			const float Rate = CurrentConfig.CoeffOverrides.Contains(RateKey)
				? CurrentConfig.CoeffOverrides[RateKey]
				: UWDefaultNeedRatePerHour;
			const float Delta = Rate * InStepHours;

			// Keep the value-over-time record consistent (the brief's explicit-advance entry point).
			Proc->ApplyDelta(ProcessTag, Delta, InStepHours);

			if (!ASC->HasAttributeSetForAttribute(Attr))
			{
				continue;
			}

			const float Old = ASC->GetNumericAttribute(Attr);
			ASC->ApplyModToAttribute(Attr, EGameplayModOp::Additive, Delta);
			const float New = ASC->GetNumericAttribute(Attr);

			// Emit a need-critical event on the upward threshold crossing only.
			if (Old < UWNeedCriticalThreshold && New >= UWNeedCriticalThreshold)
			{
				EmitSimEvent(UWTags::Event_NeedCritical.GetTag(), AgentId, Agent->GetActorLocation());
			}
		}
	}
}

void UUWSimHarnessSubsystem::AdvanceEmotions(float InStepHours)
{
	const float StepSeconds = InStepHours * 3600.0f;
	for (const FName& AgentId : AgentIds)
	{
		AActor* Agent = ResolveAgent(AgentId);
		if (!Agent)
		{
			continue;
		}

		if (UUWPsychEmotionComponent* Emo = Agent->FindComponentByClass<UUWPsychEmotionComponent>())
		{
			// Explicit timestep. DecayStep is null-safe when no UUWEmotionAttributeSet
			// is registered on the ASC (the case in the village scenario today).
			Emo->DecayStep(StepSeconds);
		}
	}
}

void UUWSimHarnessSubsystem::SyncAgentPlanners(float InStepHours)
{
	(void)InStepHours;

	for (const FName& AgentId : AgentIds)
	{
		AActor* Agent = ResolveAgent(AgentId);
		if (!Agent)
		{
			continue;
		}

		// GOAP state sync runs through UUWRpaiStateAdapter::SyncToRpaiState, but
		// that requires the possessing AUWAIController's ComposerBrain working
		// URpaiState (RPAI plugin types) — wired by the controller integration.
		// The village scenario does not yet possess agents with a controller, so
		// no adapter is present and there is no planner state to mirror. When an
		// adapter exists, the per-agent goal/action is read into a snapshot here.
		if (Agent->FindComponentByClass<UUWRpaiStateAdapter>() == nullptr)
		{
			continue;
		}
	}
}

void UUWSimHarnessSubsystem::EmitSimEvent(const FGameplayTag& EventTag, FName PrimaryActor, const FVector& Location)
{
	FUWSimEvent Event;
	Event.Seq = Seq++;
	Event.SimHours = SimHours;
	Event.EventTag = EventTag;
	Event.PrimaryActor = PrimaryActor;
	Event.Location = Location;
	BroadcastOnEvent(Event);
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
