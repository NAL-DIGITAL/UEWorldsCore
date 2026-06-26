// Copyright NALWorlds Team. All Rights Reserved.
//
// Core data types for the universal simulation layer.
// See docs/architecture/universal-simulation-architecture.md sections 6.1-6.3.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "GameplayTagsManager.h"
#include "AttributeSet.h"
#include "GameplayEffect.h"
#include "UWSimulationTypes.generated.h"

// =============================================================================
// Severity stages — universal scale used by needs, conditions, contagions.
// =============================================================================
UENUM(BlueprintType)
enum class EUWSeverityStage : uint8
{
	None      UMETA(DisplayName = "None"),
	Mild      UMETA(DisplayName = "Mild"),
	Moderate  UMETA(DisplayName = "Moderate"),
	Severe    UMETA(DisplayName = "Severe"),
	Critical  UMETA(DisplayName = "Critical")
};

// =============================================================================
// FUWProcessDef — value-over-time rule
//   Drives any monotonic process: rot, rust, hunger, growth, healing, decay.
//   See arch doc section 6.1.
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWProcessDef : public FTableRowBase
{
	GENERATED_BODY()

	/** Process identity — UW.Process.Rot.Food, UW.Process.Rust.Iron, etc. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process")
	FGameplayTag ProcessTag;

	/** Attribute being driven on the owner (e.g., Hunger, Severity, Wetness). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process")
	FGameplayAttribute TargetAttribute;

	/** Base rate in attribute units per real-world hour (positive = increase). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process")
	float BaseRatePerHour = 1.0f;

	/** Tags on owner that accelerate the process (each adds Multiplier). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process|Modifiers")
	TMap<FGameplayTag, float> AccelerateTags;

	/** Tags on owner that slow the process (each subtracts Multiplier, capped at 0.01x). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process|Modifiers")
	TMap<FGameplayTag, float> SlowTags;

	/** Reference temperature for the temperature modifier (°C). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process|Temperature")
	float BaseTempC = 20.0f;

	/** Rate multiplier per °C above BaseTempC. Rate *= (1 + (T - Base) * Coeff). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process|Temperature")
	float TempCoefficient = 0.0f;

	/** Threshold value at which the transition fires (e.g., 100 = spoiled, fully grown). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process|Transition")
	float TransitionThreshold = 100.0f;

	/** GameplayEffect applied to owner when threshold is crossed (e.g., apply Spoiled condition). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process|Transition")
	TSoftClassPtr<class UGameplayEffect> OnTransitionEffect;

	/** Tag replacement when threshold crossed (FromTag → ToTag on owner). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process|Transition")
	FGameplayTag ReplaceTagFrom;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process|Transition")
	FGameplayTag ReplaceTagTo;

	/** If true, process ticks even when actor is not significant (use sparingly). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Process|Performance")
	bool bIgnoreSignificance = false;
};

// =============================================================================
// FUWContagionDef — propagation rule
//   Diseases, rumors, fire, ideologies, technologies, emotional contagion.
//   See arch doc section 6.2.
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWContagionDef : public FTableRowBase
{
	GENERATED_BODY()

	/** Payload type — UW.Contagion.Disease.Influenza, UW.Contagion.Rumor, ... */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion")
	FGameplayTag PayloadTag;

	/** Granular content within the payload (which rumor? which strain?). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion")
	FGameplayTag ContentTag;

	/** Initial strength when first applied (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion")
	float InitialStrength = 1.0f;

	/** Strength decay per real-world hour. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion")
	float DecayPerHour = 0.05f;

	/** Spatial transmission radius (cm). 0 = no spatial propagation. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion|Spread")
	float TransmissionRadiusCm = 200.0f;

	/** Per-tick infection probability when a carrier is within radius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion|Spread")
	float TransmissionProbabilityPerTick = 0.1f;

	/** Tags that grant immunity / heavily resist infection. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion|Resistance")
	FGameplayTagContainer ResistanceTags;

	/** Per-resistance-tag multiplier on transmission probability. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion|Resistance")
	float ResistanceMultiplier = 0.1f;

	/** GameplayEffect applied to newly-infected target (the symptoms). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion|Effect")
	TSoftClassPtr<class UGameplayEffect> OnInfectEffect;

	/** If true, also spreads through social/faction edges (not just spatial). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Contagion|Spread")
	bool bSpreadThroughSocial = false;
};

// =============================================================================
// FUWReactionDef — event-condition-action rule
//   Universal ECA over GameplayMessageSubsystem.
//   Powers chemical reactions, social responses, emotional appraisal.
//   See arch doc section 6.3.
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWReactionDef : public FTableRowBase
{
	GENERATED_BODY()

	/** Trigger event tag (channel on GameplayMessageSubsystem). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Trigger")
	FGameplayTag TriggerEventTag;

	/** Source actor must satisfy this tag query (its OwnedGameplayTags). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Conditions")
	FGameplayTagQuery SourceQuery;

	/** Target actor must satisfy this tag query. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Conditions")
	FGameplayTagQuery TargetQuery;

	/** Environment context tags (biome, weather) must satisfy this. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Conditions")
	FGameplayTagQuery EnvironmentQuery;

	/** Temperature range gate (°C, from ThermoForge query at source location). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Conditions")
	float MinTempC = -100000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Conditions")
	float MaxTempC = 100000.0f;

	/** Probability gate (0..1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Conditions")
	float Chance = 1.0f;

	/** Effects applied to the source actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Effects")
	TArray<TSoftClassPtr<class UGameplayEffect>> SourceEffects;

	/** Effects applied to the target actor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Effects")
	TArray<TSoftClassPtr<class UGameplayEffect>> TargetEffects;

	/** Tag replacement on source (e.g., Water → Steam). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|TagReplacement")
	FGameplayTag SourceTagReplaceFrom;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|TagReplacement")
	FGameplayTag SourceTagReplaceTo;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|TagReplacement")
	FGameplayTag TargetTagReplaceFrom;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|TagReplacement")
	FGameplayTag TargetTagReplaceTo;

	/** OCC appraisal for witnessing NPCs: which goal is affected? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Appraisal")
	FGameplayTag AppraisalGoalTag;

	/** Congruence: -1 = harms goal, +1 = helps goal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Appraisal", meta = (ClampMin = "-1", ClampMax = "1"))
	float AppraisalCongruence = 0.0f;

	/** Likelihood change broadcast to witnesses (-1..+1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Appraisal", meta = (ClampMin = "-1", ClampMax = "1"))
	float AppraisalLikelihood = 0.0f;

	/** Radius (cm) within which witnesses appraise the event. 0 disables witness appraisal. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Appraisal")
	float WitnessRadiusCm = 1500.0f;

	/** Visual/audio cue tag (routes through GameplayCueManager). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reaction|Cue")
	FGameplayTag VisualCueTag;
};

// =============================================================================
// FUWReactionMessage — payload routed through GameplayMessageSubsystem
//   Reaction system listens on TriggerEventTag channels and reads this struct.
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWReactionMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Category = "Reaction")
	TWeakObjectPtr<AActor> Source = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "Reaction")
	TWeakObjectPtr<AActor> Target = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "Reaction")
	FGameplayTag EventTag;

	UPROPERTY(BlueprintReadWrite, Category = "Reaction")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(BlueprintReadWrite, Category = "Reaction")
	FGameplayTagContainer ContextTags;

	UPROPERTY(BlueprintReadWrite, Category = "Reaction")
	float Magnitude = 1.0f;

	/** OCC appraisal: signed change in goal likelihood (-1..+1). Replaces overloaded use of Magnitude. */
	UPROPERTY(BlueprintReadWrite, Category = "Reaction|Appraisal")
	float DeltaLikelihood = 0.0f;

	/** OCC appraisal: goal congruence (-1 = harms goal, +1 = helps goal). */
	UPROPERTY(BlueprintReadWrite, Category = "Reaction|Appraisal")
	float Congruence = 0.0f;

	/** OCC appraisal: goal tag (which goal of the witness is affected). */
	UPROPERTY(BlueprintReadWrite, Category = "Reaction|Appraisal")
	FGameplayTag GoalTag;
};

// =============================================================================
// FUWConditionStage — RimWorld Hediff-style stage definition
//   Used inside UUWConditionDef in UWBio. Declared here so simulation engines
//   can reason about stages without depending on UWBio.
// =============================================================================
USTRUCT(BlueprintType)
struct UWSIMULATION_API FUWConditionStage
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	FString Label;

	/** Minimum severity to enter this stage (0..MaxSeverity). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	float MinSeverity = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	EUWSeverityStage Severity = EUWSeverityStage::Mild;

	/** Effects applied while in this stage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	TArray<TSoftClassPtr<class UGameplayEffect>> StageEffects;

	/** Tags granted while in this stage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stage")
	FGameplayTagContainer GrantedTags;
};
