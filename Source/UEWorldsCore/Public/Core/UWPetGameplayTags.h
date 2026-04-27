// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWPetGameplayTags — Tags for the Pet School subsystem.
 * Covers life-cycle stages, gameplay events, and stat identifiers used by
 * UWPetSchoolSubsystem, AUWPetEgg, and AUWPetCompanion.
 */
namespace UWTags
{
	// ========== Pet Life-Cycle Stages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Stage_Egg;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Stage_Baby;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Stage_Adult;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Stage_Elder;

	// ========== Pet Action Events ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Action_Hatched;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Action_Evolved;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Action_Bred;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Action_Traded;

	// ========== Pet Stat Identifiers ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Stat_Health;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Stat_Speed;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Stat_Damage;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Stat_Loyalty;
	extern UEWORLDSCORE_API FNativeGameplayTag Pet_Stat_Hunger;
}
