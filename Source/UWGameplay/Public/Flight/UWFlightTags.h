// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWFlightTags — Native gameplay tags for the 6-DoF flight component.
 *
 *   - State tags describe the dynamic phase of flight (idle, cruise,
 *     stalled, boosting). They map to EUWFlightMode-independent transient
 *     flags on the component.
 *   - Mode tags mirror EUWFlightMode so designers can author content
 *     (sound banks, FX, AI behaviours) keyed on the flight environment
 *     without referencing the enum directly.
 */
namespace UWTags
{
	// ========== Flight State ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Flight_State_Idle;
	extern UWGAMEPLAY_API FNativeGameplayTag Flight_State_Cruise;
	extern UWGAMEPLAY_API FNativeGameplayTag Flight_State_Stalled;
	extern UWGAMEPLAY_API FNativeGameplayTag Flight_State_Boosting;

	// ========== Flight Mode ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Flight_Mode_Atmospheric;
	extern UWGAMEPLAY_API FNativeGameplayTag Flight_Mode_Space;
	extern UWGAMEPLAY_API FNativeGameplayTag Flight_Mode_Hover;
}
