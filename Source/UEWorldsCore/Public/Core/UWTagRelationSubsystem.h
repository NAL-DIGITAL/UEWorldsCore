// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWTagRelationTypes.h"
#include "UWTagRelationSubsystem.generated.h"

class UDataTable;

/**
 * UWTagRelationSubsystem — evaluates tag relations at runtime.
 *
 * Three query paths:
 * 1. IMPLIES:   ExpandImplications(Tags) — adds all implied Property/Affordance tags.
 *               Called once at classification/spawn time. Deterministic.
 *
 * 2. REACTS:    EvaluateReactions(Signal, ObjectTags) — returns which States to add/remove.
 *               Called when a Signal fires. Enables emergent reaction chains.
 *
 * 3. SATISFIES: QuerySatisfiers(NeedTag) — returns Affordances that satisfy a Need.
 *               Called by AI utility system during decision-making.
 *
 * Relations are loaded from DataTables (FUWTagRelation rows) or registered in code.
 * GameFeaturePlugins can add their own relations at activation time.
 */
UCLASS()
class UEWORLDSCORE_API UUWTagRelationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Get subsystem from world context */
	UFUNCTION(BlueprintPure, Category = "UE Worlds|Tags", meta = (WorldContext = "WorldContextObject"))
	static UUWTagRelationSubsystem* Get(const UObject* WorldContextObject);

	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	// ========== Registration ==========

	/** Register a single relation */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Tags")
	void RegisterRelation(const FUWTagRelation& Relation);

	/** Bulk-load relations from a DataTable (row type: FUWTagRelation) */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Tags")
	void LoadRelationsFromDataTable(UDataTable* DataTable);

	/** Remove all relations with the given source tag */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Tags")
	void UnregisterRelationsBySource(FGameplayTag SourceTag);

	/** Clear all registered relations */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Tags")
	void ClearAllRelations();

	// ========== IMPLIES — Static Expansion ==========

	/**
	 * Expand a tag container with all IMPLIES relations.
	 * For each tag in the container, adds all implied tags (recursively).
	 * Call this at classification/spawn time.
	 *
	 * @param InOutTags  Tag container to expand in-place
	 * @return Number of tags added
	 */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Tags|Implies")
	int32 ExpandImplications(UPARAM(ref) FGameplayTagContainer& InOutTags) const;

	/** Get all tags implied by a single source tag (non-recursive) */
	UFUNCTION(BlueprintPure, Category = "UE Worlds|Tags|Implies")
	FGameplayTagContainer GetImpliedTags(FGameplayTag SourceTag) const;

	// ========== REACTS — Dynamic Signal Evaluation ==========

	/**
	 * Evaluate what happens when a Signal hits an object with the given tags.
	 * Checks all REACTS relations where SourceTag matches the Signal
	 * and ConditionTag is present in ObjectTags.
	 *
	 * @param SignalTag   The signal that fired (e.g., Signal.Environment.FireStarted)
	 * @param ObjectTags  The target object's current tags (Properties + States)
	 * @return Which tags to add/remove on the target
	 */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Tags|Reacts")
	FUWReactionResult EvaluateReactions(FGameplayTag SignalTag, const FGameplayTagContainer& ObjectTags) const;

	// ========== SATISFIES — AI Utility Query ==========

	/**
	 * Find all affordances that can satisfy a given need.
	 * Returns relations sorted by weight (highest first).
	 *
	 * @param NeedTag  The need to satisfy (e.g., Need.Physiological.Hunger)
	 * @return Array of SATISFIES relations (SourceTag = Affordance, Weight = effectiveness)
	 */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Tags|Satisfies")
	TArray<FUWTagRelation> QuerySatisfiers(FGameplayTag NeedTag) const;

	/**
	 * Find all needs that a given affordance can satisfy.
	 *
	 * @param AffordanceTag  The affordance (e.g., Affordance.Satisfy.Hunger)
	 * @return Array of SATISFIES relations (TargetTag = Need, Weight = effectiveness)
	 */
	UFUNCTION(BlueprintCallable, Category = "UE Worlds|Tags|Satisfies")
	TArray<FUWTagRelation> QueryNeedsSatisfiedBy(FGameplayTag AffordanceTag) const;

	// ========== Debug / Query ==========

	/** Get total number of registered relations */
	UFUNCTION(BlueprintPure, Category = "UE Worlds|Tags")
	int32 GetRelationCount() const;

	/** Get all relations of a given type */
	UFUNCTION(BlueprintPure, Category = "UE Worlds|Tags")
	TArray<FUWTagRelation> GetRelationsByType(EUWRelationType Type) const;

protected:
	/** All IMPLIES relations indexed by source tag */
	TMultiMap<FGameplayTag, FUWTagRelation> ImpliesIndex;

	/** All REACTS relations indexed by signal (source) tag */
	TMultiMap<FGameplayTag, FUWTagRelation> ReactsIndex;

	/** All SATISFIES relations indexed by target (need) tag */
	TMultiMap<FGameplayTag, FUWTagRelation> SatisfiesByNeedIndex;

	/** All SATISFIES relations indexed by source (affordance) tag */
	TMultiMap<FGameplayTag, FUWTagRelation> SatisfiesByAffordanceIndex;

	/** Flat array of all relations (for serialization/debug) */
	TArray<FUWTagRelation> AllRelations;

private:
	/** Index a relation into the appropriate lookup map */
	void IndexRelation(const FUWTagRelation& Relation);
};
