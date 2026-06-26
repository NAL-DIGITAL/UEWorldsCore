// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWDirectorIncident — DataAsset describing a single narrative incident the
// UWDirectorSubsystem may trigger when world conditions match.  Modeled after
// Left 4 Dead's AI Director "incident" concept: each incident is a discrete
// event (e.g. ambush, lull, reinforcements) gated by Director state, current
// intensity, aggregate fear, faction tension, and a cooldown.
//
// Triggering an incident broadcasts TriggerEventTag through
// UGameplayMessageSubsystem with an FUWReactionMessage payload, so existing
// systems (spawners, dialogue, music) can listen without coupling to the
// Director directly.
//
// See docs/architecture/universal-simulation-architecture.md and the
// 2026-06-02 Sprint 2 spec for the surrounding pipeline.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWDirectorIncident.generated.h"

UCLASS(BlueprintType, meta = (DisplayName = "UW Director Incident"))
class UWSIMULATION_API UUWDirectorIncident : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Stable identity tag — e.g. UW.Director.Incident.Ambush. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FGameplayTag IncidentTag;

	/** Human-readable name (for debug UI / authoring tools). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	// ── Director-state gates ─────────────────────────────────────────
	// If multiple bRequires* flags are true, ANY matching state allows
	// the incident.  If none are true the incident is always state-valid.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|State")
	bool bRequiresBuildUp = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|State")
	bool bRequiresFade = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|State")
	bool bRequiresSustain = false;

	// ── Intensity gate ───────────────────────────────────────────────

	/** Required min Director intensity (inclusive). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|Intensity",
		meta = (ClampMin = "0", ClampMax = "1"))
	float MinIntensity = 0.0f;

	/** Required max Director intensity (inclusive). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|Intensity",
		meta = (ClampMin = "0", ClampMax = "1"))
	float MaxIntensity = 1.0f;

	// ── Aggregate fear gate ──────────────────────────────────────────
	// Aggregate fear is computed by averaging the Fear attribute (0..100)
	// of every UWPsychEmotionComponent in the world, then normalised to
	// 0..1.  Use to require a "scared crowd" before an incident.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|Fear",
		meta = (ClampMin = "0", ClampMax = "1"))
	float MinAggregateFear = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|Fear",
		meta = (ClampMin = "0", ClampMax = "1"))
	float MaxAggregateFear = 1.0f;

	// ── Faction tension gate ─────────────────────────────────────────
	// Faction tension is the WORST (lowest) reputation between any
	// faction pair in UWFactionMatrixSubsystem.  Lower = more hostile.

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|Faction")
	int32 MinFactionTension = INT32_MIN;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|Faction")
	int32 MaxFactionTension = INT32_MAX;

	// ── Cooldown ─────────────────────────────────────────────────────

	/** Minimum game-time seconds that must elapse between two incidents. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gates|Cooldown",
		meta = (ClampMin = "0"))
	float MinCooldownSec = 60.0f;

	// ── Selection ────────────────────────────────────────────────────

	/** Weight in weighted-random selection when multiple incidents qualify. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection",
		meta = (ClampMin = "0"))
	float SelectionWeight = 1.0f;

	// ── Outcome ──────────────────────────────────────────────────────

	/**
	 * Tag broadcast on UGameplayMessageSubsystem when this incident triggers.
	 * Listeners (spawners, dialogue, music) react by tag — the Director itself
	 * does not own the gameplay consequence.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outcome")
	FGameplayTag TriggerEventTag;

	/** Intensity bump added to the Director when this incident triggers. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Outcome",
		meta = (ClampMin = "0", ClampMax = "1"))
	float IntensityBoost = 0.1f;
};
