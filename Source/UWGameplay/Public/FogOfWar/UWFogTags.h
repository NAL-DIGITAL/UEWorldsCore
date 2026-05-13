// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWFogTags — native gameplay tags for the Fog of War subsystem.
 * State tags follow the cell visibility tri-state model.
 */
namespace UWTags
{
	/** Cell or actor location has never been seen by the querying team. */
	extern UWGAMEPLAY_API FNativeGameplayTag FogOfWar_State_Hidden;

	/** Cell or actor location is currently visible to the querying team. */
	extern UWGAMEPLAY_API FNativeGameplayTag FogOfWar_State_Visible;

	/** Cell or actor location was previously seen but is not currently illuminated. */
	extern UWGAMEPLAY_API FNativeGameplayTag FogOfWar_State_Explored;
}
