// Copyright NALWorlds Team. All Rights Reserved.

#include "VehicleAdvanced/UWVehicleAdvancedTags.h"

namespace UWTags
{
	// Vehicle state
	UE_DEFINE_GAMEPLAY_TAG(Vehicle_State_Grounded, "UW.Vehicle.State.Grounded");
	UE_DEFINE_GAMEPLAY_TAG(Vehicle_State_Drifting, "UW.Vehicle.State.Drifting");
	UE_DEFINE_GAMEPLAY_TAG(Vehicle_State_Airborne, "UW.Vehicle.State.Airborne");
	UE_DEFINE_GAMEPLAY_TAG(Vehicle_State_Crashed,  "UW.Vehicle.State.Crashed");

	// Vehicle surface
	UE_DEFINE_GAMEPLAY_TAG(Vehicle_Surface_Asphalt, "UW.Vehicle.Surface.Asphalt");
	UE_DEFINE_GAMEPLAY_TAG(Vehicle_Surface_Dirt,    "UW.Vehicle.Surface.Dirt");
	UE_DEFINE_GAMEPLAY_TAG(Vehicle_Surface_Snow,    "UW.Vehicle.Surface.Snow");
	UE_DEFINE_GAMEPLAY_TAG(Vehicle_Surface_Ice,     "UW.Vehicle.Surface.Ice");
}
