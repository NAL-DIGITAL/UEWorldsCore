// Copyright NALWorlds Team. All Rights Reserved.

#include "Cooking/UWCookingRecipeLibrary.h"

namespace
{
	/** Build a sorted multiset histogram of name occurrences. */
	void BuildHistogram(const TArray<FName>& Items, TMap<FName, int32>& Out)
	{
		for (const FName& Item : Items)
		{
			Out.FindOrAdd(Item)++;
		}
	}

	/** Recipe's expected histogram (collapses Ingredient list with Count). */
	void BuildRecipeHistogram(const FUWCookingRecipe& Recipe, TMap<FName, int32>& Out)
	{
		for (const FUWCookingIngredient& Ing : Recipe.Ingredients)
		{
			if (Ing.ItemID.IsNone())
			{
				continue;
			}
			Out.FindOrAdd(Ing.ItemID) += Ing.Count;
		}
	}
}

bool UUWCookingRecipeLibrary::FindRecipeByIngredients(
	const TArray<FName>& IngredientIDs,
	int32 StationLevel,
	FName HeatTag,
	FUWCookingRecipe& OutRecipe) const
{
	if (IngredientIDs.Num() == 0)
	{
		return false;
	}

	TMap<FName, int32> Provided;
	BuildHistogram(IngredientIDs, Provided);

	const FUWCookingRecipe* BestMatch = nullptr;
	int32 BestLevel = -1;

	for (const FUWCookingRecipe& Recipe : Recipes)
	{
		if (Recipe.RequiredStationLevel > StationLevel)
		{
			continue;
		}
		if (!Recipe.RequiredHeatTag.IsNone() && Recipe.RequiredHeatTag != HeatTag)
		{
			continue;
		}

		TMap<FName, int32> Expected;
		BuildRecipeHistogram(Recipe, Expected);

		if (Expected.Num() == 0)
		{
			continue;
		}

		// Exact multiset match (every Expected[k] == Provided[k]).
		if (Expected.Num() != Provided.Num())
		{
			continue;
		}

		bool bAllMatch = true;
		for (const auto& Pair : Expected)
		{
			const int32* Found = Provided.Find(Pair.Key);
			if (!Found || *Found != Pair.Value)
			{
				bAllMatch = false;
				break;
			}
		}
		if (!bAllMatch)
		{
			continue;
		}

		// Prefer the more specialised recipe (higher station level wins).
		if (Recipe.RequiredStationLevel > BestLevel)
		{
			BestMatch = &Recipe;
			BestLevel = Recipe.RequiredStationLevel;
		}
	}

	if (BestMatch)
	{
		OutRecipe = *BestMatch;
		return true;
	}
	return false;
}

bool UUWCookingRecipeLibrary::GetRecipeByID(FName RecipeID, FUWCookingRecipe& OutRecipe) const
{
	if (RecipeID.IsNone())
	{
		return false;
	}
	for (const FUWCookingRecipe& Recipe : Recipes)
	{
		if (Recipe.RecipeID == RecipeID)
		{
			OutRecipe = Recipe;
			return true;
		}
	}
	return false;
}

TArray<FUWCookingRecipe> UUWCookingRecipeLibrary::GetAllRecipesForLevel(int32 Level) const
{
	TArray<FUWCookingRecipe> Out;
	Out.Reserve(Recipes.Num());
	for (const FUWCookingRecipe& Recipe : Recipes)
	{
		if (Recipe.RequiredStationLevel <= Level)
		{
			Out.Add(Recipe);
		}
	}
	return Out;
}
