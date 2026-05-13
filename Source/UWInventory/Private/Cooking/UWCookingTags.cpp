// Copyright NALWorlds Team. All Rights Reserved.

#include "Cooking/UWCookingTags.h"

namespace UWTags
{
	// Heat Sources
	UE_DEFINE_GAMEPLAY_TAG(Cooking_Heat_Fire,            "UW.Cooking.Heat.Fire");
	UE_DEFINE_GAMEPLAY_TAG(Cooking_Heat_Stove,           "UW.Cooking.Heat.Stove");
	UE_DEFINE_GAMEPLAY_TAG(Cooking_Heat_Magic,           "UW.Cooking.Heat.Magic");

	// Ingredient Categories
	UE_DEFINE_GAMEPLAY_TAG(Cooking_Ingredient_Meat_Raw,  "UW.Cooking.Ingredient.Meat.Raw");
	UE_DEFINE_GAMEPLAY_TAG(Cooking_Ingredient_Vegetable, "UW.Cooking.Ingredient.Vegetable");

	// Outcomes
	UE_DEFINE_GAMEPLAY_TAG(Cooking_Result_Success,       "UW.Cooking.Result.Success");
	UE_DEFINE_GAMEPLAY_TAG(Cooking_Result_Burned,        "UW.Cooking.Result.Burned");
}
