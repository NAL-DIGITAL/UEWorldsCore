// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWDirectorSubsystem — L4D-style narrative AI Director.
//
// Samples world state (aggregate fear via UWPsychEmotionComponent, faction
// tension via UWFactionMatrixSubsystem) once per second, smooths it into a
// scalar Intensity ∈ [0,1], runs a three-state machine (BuildUp → Sustain →
// Fade → BuildUp), and during BuildUp picks a qualifying UUWDirectorIncident
// DataAsset via weighted random and broadcasts its TriggerEventTag through
// UGameplayMessageSubsystem.  The actual gameplay consequence (spawning
// enemies, swelling music, kicking dialogue) is owned by listeners; the
// Director only schedules and pressures.
//
// The Director is server-authoritative: TickDirector early-outs on NM_Client.
// State lives only on the server (UWorldSubsystem instances are not
// replicated). Clients that need to display intensity should subscribe to
// the OnIncidentTriggered / OnStateChanged delegates on a replicated proxy
// actor, or query the server via RPC.
//
// To avoid a circular module dependency (UWPsych and UWSocial already depend
// on UWSimulation), this module looks up UWPsychEmotionComponent and
// UUWFactionMatrixSubsystem at runtime via FindObject<UClass>(...) and reads
// data through UPROPERTY reflection.  If either module is unloaded the
// Director gracefully degrades to neutral values.
//
// See docs/architecture/universal-simulation-architecture.md and the
// 2026-06-02 Sprint 2 spec for context.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWDirectorSubsystem.generated.h"

class UUWDirectorIncident;

/** High-level Director phase. */
UENUM(BlueprintType)
enum class EUWDirectorState : uint8
{
	Fade     UMETA(DisplayName = "Fade"),
	BuildUp  UMETA(DisplayName = "BuildUp"),
	Sustain  UMETA(DisplayName = "Sustain")
};

UCLASS(BlueprintType)
class UWSIMULATION_API UUWDirectorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ── USubsystem ───────────────────────────────────────────────────
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Convenience accessor from any object with a world context. */
	UFUNCTION(BlueprintPure, Category = "UW|Director", meta = (WorldContext = "WorldContextObject"))
	static UUWDirectorSubsystem* Get(const UObject* WorldContextObject);

	// ── Read API ─────────────────────────────────────────────────────

	UFUNCTION(BlueprintPure, Category = "UW|Director")
	float GetIntensity() const { return Intensity; }

	UFUNCTION(BlueprintPure, Category = "UW|Director")
	EUWDirectorState GetState() const { return State; }

	UFUNCTION(BlueprintPure, Category = "UW|Director")
	float GetAggregateFear() const { return AggregateFear; }

	UFUNCTION(BlueprintPure, Category = "UW|Director")
	int32 GetFactionTension() const { return FactionTension; }

	UFUNCTION(BlueprintPure, Category = "UW|Director")
	float GetTimeSinceLastIncident() const { return TimeSinceLastIncident; }

	// ── Incident pool ────────────────────────────────────────────────

	/** Add an incident DataAsset to the active selection pool. */
	UFUNCTION(BlueprintCallable, Category = "UW|Director")
	void RegisterIncident(UUWDirectorIncident* Incident);

	/** Remove an incident from the selection pool. */
	UFUNCTION(BlueprintCallable, Category = "UW|Director")
	void UnregisterIncident(UUWDirectorIncident* Incident);

	/** Number of registered incidents (debug/UI). */
	UFUNCTION(BlueprintPure, Category = "UW|Director")
	int32 GetRegisteredIncidentCount() const { return Incidents.Num(); }

	/**
	 * Bypass all gates and trigger an incident by its IncidentTag.
	 * Returns true if a matching incident was found and broadcast.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Director")
	bool ForceTriggerIncident(FGameplayTag IncidentTag);

	// ── Tuning ───────────────────────────────────────────────────────

	/** Tick rate of the Director sampling loop. Default 1 Hz. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Director|Tuning",
		meta = (ClampMin = "0.1", ClampMax = "30"))
	float TickRateHz = 1.0f;

	/** Intensity >= this enters Sustain. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Director|Thresholds",
		meta = (ClampMin = "0", ClampMax = "1"))
	float SustainThreshold = 0.7f;

	/** Intensity <= this enters Fade. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Director|Thresholds",
		meta = (ClampMin = "0", ClampMax = "1"))
	float FadeThreshold = 0.2f;

	/** Passive intensity drop per second while in Fade. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Director|Drift",
		meta = (ClampMin = "0", ClampMax = "1"))
	float FadeRatePerSec = 0.05f;

	/** Passive intensity climb per second while in BuildUp (incidents add discrete jumps). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Director|Drift",
		meta = (ClampMin = "0", ClampMax = "1"))
	float BuildUpRatePerSec = 0.01f;

	/** Seconds of Fade before forcing a return to BuildUp. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Director|Pacing",
		meta = (ClampMin = "0"))
	float MaxFadeDurationSec = 30.0f;

	/** Seconds of Sustain before forcing a release into Fade. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Director|Pacing",
		meta = (ClampMin = "0"))
	float MaxSustainDurationSec = 60.0f;

	/** Minimum seconds since the last incident before BuildUp may select another. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Director|Pacing",
		meta = (ClampMin = "0"))
	float BuildUpGraceSec = 5.0f;

	/**
	 * Weight given to externally-sourced pressure (fear, faction tension) when
	 * sampling Intensity each tick.  Computed pressure is blended into Intensity
	 * via Intensity = lerp(Intensity, Pressure, ExternalPressureBlend * dt).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Director|Tuning",
		meta = (ClampMin = "0", ClampMax = "1"))
	float ExternalPressureBlend = 0.25f;

	// ── Events ───────────────────────────────────────────────────────

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnIncidentTriggered, FGameplayTag, IncidentTag);

	/** Fired whenever an incident triggers (forced or selected). */
	UPROPERTY(BlueprintAssignable, Category = "UW|Director|Events")
	FOnIncidentTriggered OnIncidentTriggered;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnStateChanged,
		EUWDirectorState, OldState,
		EUWDirectorState, NewState);

	/** Fired when the Director's FSM transitions between states. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Director|Events")
	FOnStateChanged OnStateChanged;

protected:
	// ── Tick pipeline ────────────────────────────────────────────────
	void TickDirector();
	void SampleWorldState();
	void UpdateState();
	void TrySelectIncident();
	void TriggerIncident(UUWDirectorIncident* Incident, bool bForced);

	// ── World queries (reflection-based to avoid module cycles) ──────
	float ComputeAggregateFear() const;
	int32 ComputeFactionTension() const;
	bool CheckIncidentGates(const UUWDirectorIncident* Incident) const;

private:
	/** Active selection pool. */
	UPROPERTY()
	TArray<TObjectPtr<UUWDirectorIncident>> Incidents;

	/** Smoothed intensity. Server-side only — UWorldSubsystems don't replicate. */
	UPROPERTY()
	float Intensity = 0.0f;

	/** Current FSM state. */
	UPROPERTY()
	EUWDirectorState State = EUWDirectorState::BuildUp;

	/** Latest sample of average normalised fear (0..1). */
	UPROPERTY()
	float AggregateFear = 0.0f;

	/** Latest sample of worst faction reputation. */
	UPROPERTY()
	int32 FactionTension = 0;

	/** Game-time seconds since the last incident triggered. */
	float TimeSinceLastIncident = 0.0f;

	/** Game-time seconds spent in the current state. */
	float TimeInState = 0.0f;

	/** Per-incident cooldown (IncidentTag → game-seconds remaining). */
	TMap<FGameplayTag, float> CooldownRemaining;

	/** Cached actor-iteration tick handle. */
	FTimerHandle TickTimer;
};
