// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWCookingTags — tags for cooking stations, ingredients, heat sources, and results.
 * Recipes match against RequiredHeatTag / ingredient tags via GameplayTag matching.
 */
namespace UWTags
{
	// ========== Heat Sources ==========
	extern UWINVENTORY_API FNativeGameplayTag Cooking_Heat_Fire;
	extern UWINVENTORY_API FNativeGameplayTag Cooking_Heat_Stove;
	extern UWINVENTORY_API FNativeGameplayTag Cooking_Heat_Magic;

	// ========== Ingredient Categories ==========
	extern UWINVENTORY_API FNativeGameplayTag Cooking_Ingredient_Meat_Raw;
	extern UWINVENTORY_API FNativeGameplayTag Cooking_Ingredient_Vegetable;

	// ========== Outcomes ==========
	extern UWINVENTORY_API FNativeGameplayTag Cooking_Result_Success;
	extern UWINVENTORY_API FNativeGameplayTag Cooking_Result_Burned;
}
