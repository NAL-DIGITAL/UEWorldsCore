// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWVehicleAdvancedTags — gameplay tags for the advanced vehicle subsystem.
 *
 * State tags describe the current high-level vehicle status (grounded,
 * drifting, airborne, crashed).  Surface tags describe what the wheels are
 * rolling on; surfaces map to friction/sound/particle profiles.
 */
namespace UWTags
{
	// ========== Vehicle State ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Vehicle_State_Grounded;
	extern UWGAMEPLAY_API FNativeGameplayTag Vehicle_State_Drifting;
	extern UWGAMEPLAY_API FNativeGameplayTag Vehicle_State_Airborne;
	extern UWGAMEPLAY_API FNativeGameplayTag Vehicle_State_Crashed;

	// ========== Vehicle Surface ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Vehicle_Surface_Asphalt;
	extern UWGAMEPLAY_API FNativeGameplayTag Vehicle_Surface_Dirt;
	extern UWGAMEPLAY_API FNativeGameplayTag Vehicle_Surface_Snow;
	extern UWGAMEPLAY_API FNativeGameplayTag Vehicle_Surface_Ice;
}
