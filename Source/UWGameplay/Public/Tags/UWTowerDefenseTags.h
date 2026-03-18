// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWTowerDefenseTags — Tags for tower defense game mode: tower types, TD states, and enemy categories.
 */
namespace UWTags
{
	// ========== Game Mode ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_TowerDefense;

	// ========== Tower Types ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Tower_Arrow;
	extern UWGAMEPLAY_API FNativeGameplayTag Tower_Cannon;
	extern UWGAMEPLAY_API FNativeGameplayTag Tower_Magic;
	extern UWGAMEPLAY_API FNativeGameplayTag Tower_Frost;
	extern UWGAMEPLAY_API FNativeGameplayTag Tower_Fire;
	extern UWGAMEPLAY_API FNativeGameplayTag Tower_Support;
	extern UWGAMEPLAY_API FNativeGameplayTag Tower_Barricade;

	// ========== TD States ==========
	extern UWGAMEPLAY_API FNativeGameplayTag TDState_Setup;
	extern UWGAMEPLAY_API FNativeGameplayTag TDState_Wave;
	extern UWGAMEPLAY_API FNativeGameplayTag TDState_Intermission;
	extern UWGAMEPLAY_API FNativeGameplayTag TDState_Victory;
	extern UWGAMEPLAY_API FNativeGameplayTag TDState_Defeat;

	// ========== TD Enemy Categories ==========
	extern UWGAMEPLAY_API FNativeGameplayTag TDEnemy_Basic;
	extern UWGAMEPLAY_API FNativeGameplayTag TDEnemy_Fast;
	extern UWGAMEPLAY_API FNativeGameplayTag TDEnemy_Tank;
	extern UWGAMEPLAY_API FNativeGameplayTag TDEnemy_Flying;
	extern UWGAMEPLAY_API FNativeGameplayTag TDEnemy_Boss;
	extern UWGAMEPLAY_API FNativeGameplayTag TDEnemy_Healer;
	extern UWGAMEPLAY_API FNativeGameplayTag TDEnemy_Stealth;
}
