// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Cooking/UWCookingTypes.h"
#include "UWCookingRecipeLibrary.generated.h"

/**
 * UWCookingRecipeLibrary — DataAsset holding all recipes for a level/mod.
 *
 * Recipe matching is multiset-based: the station sends the player-inserted
 * ingredient IDs in arbitrary order, FindRecipeByIngredients picks the
 * unique recipe whose ingredient counts match. If multiple recipes match,
 * the one with the highest RequiredStationLevel wins (more specialised).
 */
UCLASS(BlueprintType, Blueprintable)
class UWINVENTORY_API UUWCookingRecipeLibrary : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** All recipes available in this library. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Cooking|Library")
	TArray<FUWCookingRecipe> Recipes;

	/**
	 * Find the recipe matching the supplied ingredient multiset.
	 * Order-insensitive. Each entry in IngredientIDs is one item.
	 *
	 * @param IngredientIDs    Multiset of inserted item identifiers.
	 * @param StationLevel     Caller's station level (recipe filtered out if too high).
	 * @param HeatTag          Heat source available (NAME_None = any).
	 * @param OutRecipe        Best-matching recipe (highest RequiredStationLevel).
	 * @return true if a recipe was found.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Cooking|Library")
	bool FindRecipeByIngredients(
		const TArray<FName>& IngredientIDs,
		int32 StationLevel,
		FName HeatTag,
		FUWCookingRecipe& OutRecipe) const;

	/** Lookup a recipe by ID. */
	UFUNCTION(BlueprintCallable, Category = "UW Cooking|Library")
	bool GetRecipeByID(FName RecipeID, FUWCookingRecipe& OutRecipe) const;

	/** Return every recipe whose RequiredStationLevel <= Level. */
	UFUNCTION(BlueprintCallable, Category = "UW Cooking|Library")
	TArray<FUWCookingRecipe> GetAllRecipesForLevel(int32 Level) const;
};
