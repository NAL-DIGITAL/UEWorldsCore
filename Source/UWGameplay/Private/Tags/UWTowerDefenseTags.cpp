// Copyright NALWorlds Team. All Rights Reserved.

#include "Tags/UWTowerDefenseTags.h"

namespace UWTags
{
	// Game Mode
	UE_DEFINE_GAMEPLAY_TAG(Mode_TowerDefense, "UW.Mode.TowerDefense");

	// Tower Types
	UE_DEFINE_GAMEPLAY_TAG(Tower_Arrow, "UW.Tower.Arrow");
	UE_DEFINE_GAMEPLAY_TAG(Tower_Cannon, "UW.Tower.Cannon");
	UE_DEFINE_GAMEPLAY_TAG(Tower_Magic, "UW.Tower.Magic");
	UE_DEFINE_GAMEPLAY_TAG(Tower_Frost, "UW.Tower.Frost");
	UE_DEFINE_GAMEPLAY_TAG(Tower_Fire, "UW.Tower.Fire");
	UE_DEFINE_GAMEPLAY_TAG(Tower_Support, "UW.Tower.Support");
	UE_DEFINE_GAMEPLAY_TAG(Tower_Barricade, "UW.Tower.Barricade");

	// TD States
	UE_DEFINE_GAMEPLAY_TAG(TDState_Setup, "UW.TDState.Setup");
	UE_DEFINE_GAMEPLAY_TAG(TDState_Wave, "UW.TDState.Wave");
	UE_DEFINE_GAMEPLAY_TAG(TDState_Intermission, "UW.TDState.Intermission");
	UE_DEFINE_GAMEPLAY_TAG(TDState_Victory, "UW.TDState.Victory");
	UE_DEFINE_GAMEPLAY_TAG(TDState_Defeat, "UW.TDState.Defeat");

	// TD Enemy Categories
	UE_DEFINE_GAMEPLAY_TAG(TDEnemy_Basic, "UW.TDEnemy.Basic");
	UE_DEFINE_GAMEPLAY_TAG(TDEnemy_Fast, "UW.TDEnemy.Fast");
	UE_DEFINE_GAMEPLAY_TAG(TDEnemy_Tank, "UW.TDEnemy.Tank");
	UE_DEFINE_GAMEPLAY_TAG(TDEnemy_Flying, "UW.TDEnemy.Flying");
	UE_DEFINE_GAMEPLAY_TAG(TDEnemy_Boss, "UW.TDEnemy.Boss");
	UE_DEFINE_GAMEPLAY_TAG(TDEnemy_Healer, "UW.TDEnemy.Healer");
	UE_DEFINE_GAMEPLAY_TAG(TDEnemy_Stealth, "UW.TDEnemy.Stealth");
}
