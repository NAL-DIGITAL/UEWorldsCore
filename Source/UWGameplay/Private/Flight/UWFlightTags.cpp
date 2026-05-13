// Copyright NALWorlds Team. All Rights Reserved.

#include "Flight/UWFlightTags.h"

namespace UWTags
{
	UE_DEFINE_GAMEPLAY_TAG(Flight_State_Idle,        "UW.Flight.State.Idle");
	UE_DEFINE_GAMEPLAY_TAG(Flight_State_Cruise,      "UW.Flight.State.Cruise");
	UE_DEFINE_GAMEPLAY_TAG(Flight_State_Stalled,     "UW.Flight.State.Stalled");
	UE_DEFINE_GAMEPLAY_TAG(Flight_State_Boosting,    "UW.Flight.State.Boosting");

	UE_DEFINE_GAMEPLAY_TAG(Flight_Mode_Atmospheric,  "UW.Flight.Mode.Atmospheric");
	UE_DEFINE_GAMEPLAY_TAG(Flight_Mode_Space,        "UW.Flight.Mode.Space");
	UE_DEFINE_GAMEPLAY_TAG(Flight_Mode_Hover,        "UW.Flight.Mode.Hover");
}
