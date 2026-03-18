// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "UWAffordanceRule.generated.h"

/**
 * UWAffordanceRule — a single behavioral pattern matching NPC state + object tags → action.
 *
 * Example: NPC in combat + unarmed + object has Grabbable+Swingable → GrabAndUse (temp weapon).
 * Designers create these as DataAssets — no C++ needed for new patterns.
 */
UCLASS(BlueprintType)
class UWAI_API UUWAffordanceRule : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule")
	FName RuleName;

	/** NPC must have ALL these condition tags (e.g., UW.AI.State.Combat + UW.AI.State.Unarmed) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule")
	FGameplayTagContainer NPCConditionTags;

	/** Object must have ALL these affordance tags (e.g., UW.Affordance.Grabbable + Swingable) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule")
	FGameplayTagContainer RequiredAffordances;

	/** Objects with these properties get a scoring bonus */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule")
	FGameplayTagContainer PreferredProperties;

	/** Objects with ANY of these are excluded */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule")
	FGameplayTagContainer ExcludedProperties;

	/** RPAI action tag to execute when rule matches */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule")
	FGameplayTag ResultAction;

	/** Animation to play for this interaction */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule")
	TObjectPtr<UAnimMontage> ActionMontage = nullptr;

	/** If true, picked up object becomes a temporary weapon */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule")
	bool bEquipAsWeapon = false;

	/** Higher priority rules are preferred when multiple match */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rule", meta = (ClampMin = "0.0"))
	float Priority = 1.0f;
};

/**
 * UWAffordanceRuleSet — collection of affordance rules assigned per archetype.
 * Guards get basic (grab, throw). Berserkers get extended (grab, throw, flip, kick, slam).
 */
UCLASS(BlueprintType)
class UWAI_API UUWAffordanceRuleSet : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules")
	TArray<TObjectPtr<UUWAffordanceRule>> Rules;

	/**
	 * Find best matching rule for given NPC condition tags and object tags.
	 * Returns nullptr if no rule matches.
	 */
	const UUWAffordanceRule* FindBestMatch(
		const FGameplayTagContainer& NPCConditions,
		const FGameplayTagContainer& ObjectAffordances,
		const FGameplayTagContainer& ObjectProperties) const;
};
