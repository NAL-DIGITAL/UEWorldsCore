// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Reputation/UWReputationTypes.h"
#include "UWFactionDatabase.generated.h"

/**
 * UUWFactionDatabase — Data asset that defines all factions in a world.
 *
 * Designers create one (or more) of these as Blueprint assets and populate the
 * Factions array. The UUWFactionSubsystem loads a database at runtime via
 * RegisterFactionDatabase().
 *
 * Supports:
 * - Faction lookup by tag
 * - Relationship modifier queries between faction pairs
 * - Validation helpers for editor use
 */
UCLASS(Blueprintable, BlueprintType)
class UWPROGRESSION_API UUWFactionDatabase : public UDataAsset
{
	GENERATED_BODY()

public:
	/** All factions defined in this database */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Reputation")
	TArray<FUWFactionDefinition> Factions;

	// ----- Queries -----

	/** Find a faction definition by its tag. Returns nullptr if not found. */
	const FUWFactionDefinition* FindFaction(const FGameplayTag& FactionTag) const;

	/** Get the relationship modifier from FactionA toward FactionB.
	 *  Returns 0.0 if no explicit relationship exists. */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	float GetRelationshipModifier(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const;

	/** Check whether two factions consider each other hostile (modifier < -0.3) */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	bool AreFactionsMutuallyHostile(const FGameplayTag& FactionA, const FGameplayTag& FactionB) const;

	/** Get all faction tags in this database */
	UFUNCTION(BlueprintPure, Category = "UW|Reputation")
	TArray<FGameplayTag> GetAllFactionTags() const;

#if WITH_EDITOR
	/** Validate that no duplicate faction tags exist. Logs warnings. */
	void ValidateData() const;
#endif
};
