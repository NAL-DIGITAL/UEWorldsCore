// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Engine/DataTable.h"
#include "UWTagRelationTypes.generated.h"

/**
 * Type of tag relation — determines when and how the relation is evaluated.
 *
 * IMPLIES:   Static. Applied at classification time.
 *            Taxonomy tag → Property/Affordance tags.
 *            Example: Furniture.Chair IMPLIES Property.Physical.Breakable (weight 1.0)
 *
 * REACTS:    Dynamic. Evaluated when a Signal fires at runtime.
 *            Signal + Property → State change / Effect.
 *            Example: Signal.Fire + Property.Flammable → State.Burning (weight 0.8)
 *
 * SATISFIES: AI evaluation. Scored at NPC decision time.
 *            Affordance → Need with weighted effectiveness.
 *            Example: Affordance.Satisfy.Hunger → Need.Physiological.Hunger (weight 0.7)
 */
UENUM(BlueprintType)
enum class EUWRelationType : uint8
{
	IMPLIES		UMETA(DisplayName = "Implies (Static)"),
	REACTS		UMETA(DisplayName = "Reacts (Dynamic)"),
	SATISFIES	UMETA(DisplayName = "Satisfies (AI)")
};

/**
 * Single tag relation — a row in the tag relations DataTable.
 *
 * For IMPLIES:   SourceTag = Taxonomy tag, TargetTag = implied Property/Affordance
 * For REACTS:    SourceTag = Signal tag, ConditionTag = required Property, TargetTag = resulting State
 * For SATISFIES: SourceTag = Affordance tag, TargetTag = Need tag
 *
 * Weight controls strength (0.0 = no effect, 1.0 = full effect).
 * IMPLIES weights act as probability/relevance.
 * REACTS weights scale the effect magnitude.
 * SATISFIES weights drive utility AI scoring.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWTagRelation : public FTableRowBase
{
	GENERATED_BODY()

	/** What type of relation this is */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tag Relation")
	EUWRelationType RelationType = EUWRelationType::IMPLIES;

	/** The trigger/source tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tag Relation")
	FGameplayTag SourceTag;

	/** The result/target tag */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tag Relation")
	FGameplayTag TargetTag;

	/**
	 * Optional condition tag (primarily for REACTS).
	 * For REACTS: the Property that must be present on the object for the reaction to fire.
	 * For IMPLIES/SATISFIES: unused (left empty).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tag Relation")
	FGameplayTag ConditionTag;

	/** Strength of the relation (0.0 to 1.0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tag Relation", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Weight = 1.0f;

	/** If true, removes TargetTag instead of adding it (used for REACTS: extinguish fire) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tag Relation")
	bool bRemoveTarget = false;
};

/** Result of evaluating reactions: which state changes should be applied */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWReactionResult
{
	GENERATED_BODY()

	/** Tags to add to the target */
	UPROPERTY(BlueprintReadOnly, Category = "Tag Relation")
	FGameplayTagContainer TagsToAdd;

	/** Tags to remove from the target */
	UPROPERTY(BlueprintReadOnly, Category = "Tag Relation")
	FGameplayTagContainer TagsToRemove;

	/** The matched relations (for debugging/chaining) */
	UPROPERTY(BlueprintReadOnly, Category = "Tag Relation")
	TArray<FUWTagRelation> MatchedRelations;
};
