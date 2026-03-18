// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWSportsTags — Tags for sports game modes, states, and events.
 * Used by AUWSportsGameMode, AUWGoalVolume, AUWBall, and sports UI.
 */
namespace UWTags
{
	// ========== Sport Types ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Sport_Soccer;
	extern UWGAMEPLAY_API FNativeGameplayTag Sport_Basketball;
	extern UWGAMEPLAY_API FNativeGameplayTag Sport_Hockey;
	extern UWGAMEPLAY_API FNativeGameplayTag Sport_Dodgeball;

	// ========== Sport State ==========
	extern UWGAMEPLAY_API FNativeGameplayTag SportState_Warmup;
	extern UWGAMEPLAY_API FNativeGameplayTag SportState_Playing;
	extern UWGAMEPLAY_API FNativeGameplayTag SportState_Halftime;
	extern UWGAMEPLAY_API FNativeGameplayTag SportState_Overtime;
	extern UWGAMEPLAY_API FNativeGameplayTag SportState_GameOver;

	// ========== Sport Events ==========
	extern UWGAMEPLAY_API FNativeGameplayTag SportEvent_Goal;
	extern UWGAMEPLAY_API FNativeGameplayTag SportEvent_Assist;
	extern UWGAMEPLAY_API FNativeGameplayTag SportEvent_Save;
	extern UWGAMEPLAY_API FNativeGameplayTag SportEvent_Foul;
	extern UWGAMEPLAY_API FNativeGameplayTag SportEvent_PenaltyShot;
}
