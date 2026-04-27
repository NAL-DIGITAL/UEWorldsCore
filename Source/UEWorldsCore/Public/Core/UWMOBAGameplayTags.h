// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWMOBAGameplayTags — Tags for MOBA gameplay (lanes, towers, minions, wards).
 * Used by UWMOBASubsystem, AUWLanePath, AUWMinion, AUWWardVolume.
 */
namespace UWTags
{
	// ========== Teams ==========
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Team_A;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Team_B;

	// ========== Unit Types ==========
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Unit_Minion;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Unit_Tower;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Unit_Champion;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Unit_Nexus;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Unit_JungleCamp;

	// ========== Match Events ==========
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Event_MinionKilled;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Event_TowerDestroyed;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Event_ChampionKilled;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Event_NexusDestroyed;

	// ========== Buffs ==========
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Buff_Damage;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Buff_Speed;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Buff_Vision;
	extern UEWORLDSCORE_API FNativeGameplayTag MOBA_Buff_Gold;
}
