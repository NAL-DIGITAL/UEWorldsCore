// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWMOBAGameplayTags.h"

namespace UWTags
{
	// Teams
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Team_A, "UW.MOBA.Team.A");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Team_B, "UW.MOBA.Team.B");

	// Units
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Unit_Minion,     "UW.MOBA.Unit.Minion");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Unit_Tower,      "UW.MOBA.Unit.Tower");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Unit_Champion,   "UW.MOBA.Unit.Champion");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Unit_Nexus,      "UW.MOBA.Unit.Nexus");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Unit_JungleCamp, "UW.MOBA.Unit.JungleCamp");

	// Events
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Event_MinionKilled,   "UW.MOBA.Event.MinionKilled");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Event_TowerDestroyed, "UW.MOBA.Event.TowerDestroyed");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Event_ChampionKilled, "UW.MOBA.Event.ChampionKilled");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Event_NexusDestroyed, "UW.MOBA.Event.NexusDestroyed");

	// Buffs
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Buff_Damage, "UW.MOBA.Buff.Damage");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Buff_Speed,  "UW.MOBA.Buff.Speed");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Buff_Vision, "UW.MOBA.Buff.Vision");
	UE_DEFINE_GAMEPLAY_TAG(MOBA_Buff_Gold,   "UW.MOBA.Buff.Gold");
}
