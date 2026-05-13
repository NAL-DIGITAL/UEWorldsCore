// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWTimeRewindTags — native gameplay tags for the Time Rewind system.
 */
namespace UWTags
{
	/** An actor is currently capturing snapshots into its history buffer. */
	extern UWGAMEPLAY_API FNativeGameplayTag Time_State_Recording;

	/** An actor (or the world) is currently replaying snapshots backwards. */
	extern UWGAMEPLAY_API FNativeGameplayTag Time_State_Rewinding;

	/** Time dilation is set to 0 for everything except rewinding actors. */
	extern UWGAMEPLAY_API FNativeGameplayTag Time_State_Frozen;
}
