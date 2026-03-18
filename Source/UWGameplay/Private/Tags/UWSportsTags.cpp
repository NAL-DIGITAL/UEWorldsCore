// Copyright NALWorlds Team. All Rights Reserved.

#include "Tags/UWSportsTags.h"

namespace UWTags
{
	// Sport Types
	UE_DEFINE_GAMEPLAY_TAG(Sport_Soccer, "UW.Sport.Soccer");
	UE_DEFINE_GAMEPLAY_TAG(Sport_Basketball, "UW.Sport.Basketball");
	UE_DEFINE_GAMEPLAY_TAG(Sport_Hockey, "UW.Sport.Hockey");
	UE_DEFINE_GAMEPLAY_TAG(Sport_Dodgeball, "UW.Sport.Dodgeball");

	// Sport State
	UE_DEFINE_GAMEPLAY_TAG(SportState_Warmup, "UW.SportState.Warmup");
	UE_DEFINE_GAMEPLAY_TAG(SportState_Playing, "UW.SportState.Playing");
	UE_DEFINE_GAMEPLAY_TAG(SportState_Halftime, "UW.SportState.Halftime");
	UE_DEFINE_GAMEPLAY_TAG(SportState_Overtime, "UW.SportState.Overtime");
	UE_DEFINE_GAMEPLAY_TAG(SportState_GameOver, "UW.SportState.GameOver");

	// Sport Events
	UE_DEFINE_GAMEPLAY_TAG(SportEvent_Goal, "UW.SportEvent.Goal");
	UE_DEFINE_GAMEPLAY_TAG(SportEvent_Assist, "UW.SportEvent.Assist");
	UE_DEFINE_GAMEPLAY_TAG(SportEvent_Save, "UW.SportEvent.Save");
	UE_DEFINE_GAMEPLAY_TAG(SportEvent_Foul, "UW.SportEvent.Foul");
	UE_DEFINE_GAMEPLAY_TAG(SportEvent_PenaltyShot, "UW.SportEvent.PenaltyShot");
}
