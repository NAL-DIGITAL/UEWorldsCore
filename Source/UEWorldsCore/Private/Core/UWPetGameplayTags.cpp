// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWPetGameplayTags.h"

namespace UWTags
{
	// Stages
	UE_DEFINE_GAMEPLAY_TAG(Pet_Stage_Egg,   "UW.Pet.Stage.Egg");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Stage_Baby,  "UW.Pet.Stage.Baby");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Stage_Adult, "UW.Pet.Stage.Adult");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Stage_Elder, "UW.Pet.Stage.Elder");

	// Actions
	UE_DEFINE_GAMEPLAY_TAG(Pet_Action_Hatched, "UW.Pet.Action.Hatched");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Action_Evolved, "UW.Pet.Action.Evolved");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Action_Bred,    "UW.Pet.Action.Bred");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Action_Traded,  "UW.Pet.Action.Traded");

	// Stats
	UE_DEFINE_GAMEPLAY_TAG(Pet_Stat_Health,  "UW.Pet.Stat.Health");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Stat_Speed,   "UW.Pet.Stat.Speed");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Stat_Damage,  "UW.Pet.Stat.Damage");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Stat_Loyalty, "UW.Pet.Stat.Loyalty");
	UE_DEFINE_GAMEPLAY_TAG(Pet_Stat_Hunger,  "UW.Pet.Stat.Hunger");
}
