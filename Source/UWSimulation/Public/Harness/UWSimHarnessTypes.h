// Copyright NALWorlds Team. All Rights Reserved.
//
// POD structs for the headless emergent-simulation harness.
// These are the stable contract types; all harness subsystems and sinks
// receive/produce only these types. Do not add business logic here.
// See docs/architecture/universal-simulation-architecture.md.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWSimHarnessTypes.generated.h"

// =============================================================================
// FUWSimScenarioConfig — seed + tuning knobs for a single harness run
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWSimScenarioConfig
{
	GENERATED_BODY()

	/** RNG seed for deterministic replay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	int32 Seed = 1;

	/** Number of NPC agents to populate at scenario start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	int32 AgentCount = 12;

	/** Total simulated time to run (hours). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float TotalHours = 48.f;

	/** Simulated time advanced per tick (hours). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float StepHours = 0.25f;

	/** Named coefficient overrides applied on top of the scenario's defaults. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	TMap<FName, float> CoeffOverrides;

	/** Selects the scenario factory by id (e.g., "Village", "Dungeon"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FName ScenarioId = FName("Village");

	/** Emit FUWSimMetrics every N steps (1 = every step). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	int32 MetricSampleEveryNSteps = 1;
};

// =============================================================================
// FUWSimEvent — atomic observation emitted by the harness each step
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWSimEvent
{
	GENERATED_BODY()

	/** Monotonically increasing sequence number within a run. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	int32 Seq = 0;

	/** Simulated clock time when the event occurred (hours). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float SimHours = 0;

	/** Semantic event type (e.g., UW.Event.Damage, UW.Event.Social.Greet). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FGameplayTag EventTag;

	/** Id of the acting agent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FName PrimaryActor;

	/** Id of the receiving agent (empty if none). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FName SecondaryActor;

	/** World-space location where the event occurred. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FVector Location = FVector::ZeroVector;

	/** Arbitrary float payload (damage amount, distance, etc.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	TMap<FName, float> Floats;

	/** Arbitrary string payload (item id, dialogue key, etc.). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	TMap<FName, FString> Strings;
};

// =============================================================================
// FUWSimSituation — emergent narrative moment assembled by a detector
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWSimSituation
{
	GENERATED_BODY()

	/** Simulated clock time when the situation was recognised (hours). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float SimHours = 0;

	/** Semantic situation type (e.g., UW.Situation.Combat.Ambush). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FGameplayTag SituationTag;

	/** Main agent the situation centres on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FName PrimaryActor;

	/** Other agents present when the situation was detected. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	TArray<FName> Witnesses;

	/** Machine-readable cause (event tags, agent states). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FString Cause;

	/** Human-readable narrative description (for logging / LLM injection). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FString Narrative;
};

// =============================================================================
// FUWSimAgentSnapshot — point-in-time cognitive state of one NPC
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWSimAgentSnapshot
{
	GENERATED_BODY()

	/** Stable agent id (matches FUWSimEvent::PrimaryActor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FName ActorId;

	/** Normalised need values keyed by need name (Hunger, Rest, Safety, …). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	TMap<FName, float> Needs;

	/** Normalised emotion intensities (Joy, Fear, Anger, …). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	TMap<FName, float> Emotions;

	/** Active GOAP goal name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FName CurrentGoal;

	/** Active GOAP action name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	FName CurrentAction;
};

// =============================================================================
// FUWSimMetrics — aggregate health metrics emitted every N steps
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWSimMetrics
{
	GENERATED_BODY()

	/** Simulated clock time at sample point (hours). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float SimHours = 0;

	/** Step counter at sample point. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	int32 Tick = 0;

	/** Situations detected that were NOT explicitly scripted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	int32 UnscriptedSituationCount = 0;

	/** Shannon diversity of distinct GOAP plans executed (0=uniform, higher=diverse). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float GoapPlanDiversity = 0;

	/** Fraction of agents engaged in social interactions this step (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float SocialLoopActivity = 0;

	/** Std-dev of agent reputation scores (higher = more polarised community). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float ReputationSpread = 0;

	/** Fraction of agents with at least one unmet critical need (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float UnmetNeedRatio = 0;

	/** Mean absolute change in dominant emotion across agents this step. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation|Harness")
	float EmotionVolatility = 0;
};
