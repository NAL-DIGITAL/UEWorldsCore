// Copyright NALWorlds Team. All Rights Reserved.

#include "Crowd/UWCrowdTags.h"

namespace UWCrowdTags
{
	// Formation shapes
	UE_DEFINE_GAMEPLAY_TAG(Formation_Line,    "UW.Crowd.Formation.Line");
	UE_DEFINE_GAMEPLAY_TAG(Formation_Wedge,   "UW.Crowd.Formation.Wedge");
	UE_DEFINE_GAMEPLAY_TAG(Formation_Box,     "UW.Crowd.Formation.Box");
	UE_DEFINE_GAMEPLAY_TAG(Formation_Column,  "UW.Crowd.Formation.Column");
	UE_DEFINE_GAMEPLAY_TAG(Formation_Free,    "UW.Crowd.Formation.Free");

	// Behavior stances
	UE_DEFINE_GAMEPLAY_TAG(Behavior_Aggressive, "UW.Crowd.Behavior.Aggressive");
	UE_DEFINE_GAMEPLAY_TAG(Behavior_Defensive,  "UW.Crowd.Behavior.Defensive");
	UE_DEFINE_GAMEPLAY_TAG(Behavior_HoldGround, "UW.Crowd.Behavior.HoldGround");

	// Selection state
	UE_DEFINE_GAMEPLAY_TAG(Selection_Selected,   "UW.Crowd.Selection.Selected");
	UE_DEFINE_GAMEPLAY_TAG(Selection_PartySquad, "UW.Crowd.Selection.PartySquad");
}
