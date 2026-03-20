// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AI/UWSmartLocationTypes.h"
#include "UWAmbientRuleSet.generated.h"

/**
 * UUWAmbientRuleSet — DataAsset containing rules, roles, and initial tuples
 * for a Smart Location scene. Designers author these to define NPC behaviors
 * at taverns, markets, guard posts, etc.
 */
UCLASS(BlueprintType)
class UWAI_API UUWAmbientRuleSet : public UDataAsset
{
	GENERATED_BODY()

public:
	/** STRIPS-like rules evaluated each tick to drive NPC actions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FUWAmbientRule> Rules;

	/**
	 * Tuples seeded into TupleSpace when location activates.
	 * e.g., seat(chair1), seat(chair2), counter(bar1)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FUWTuple> InitialTuples;

	/** Roles available in this scene */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|SmartLocation")
	TArray<FUWAmbientRole> Roles;

	/**
	 * Find the first matching rule for a given role, state, and tuple space context.
	 * Rules are sorted by Priority (highest first). Returns nullptr if no match.
	 */
	const FUWAmbientRule* FindMatchingRule(
		const FGameplayTag& RoleTag,
		FName CurrentState,
		const FUWTupleSpace& TupleSpace) const;
};
