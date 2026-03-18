// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWHorrorTags — Tags for horror systems: tension phases, evidence types,
 * AI behavioral states, darkness levels, and threat classifications.
 */
namespace UWTags
{
	// ========== Tension Phase Tags ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Tension_Calm;
	extern UWGAMEPLAY_API FNativeGameplayTag Tension_BuildUp;
	extern UWGAMEPLAY_API FNativeGameplayTag Tension_Peak;
	extern UWGAMEPLAY_API FNativeGameplayTag Tension_Sustain;
	extern UWGAMEPLAY_API FNativeGameplayTag Tension_Fade;

	// ========== Horror Evidence Tags (Phasmophobia-inspired) ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Evidence_EMF;
	extern UWGAMEPLAY_API FNativeGameplayTag Evidence_Temperature;
	extern UWGAMEPLAY_API FNativeGameplayTag Evidence_Fingerprints;
	extern UWGAMEPLAY_API FNativeGameplayTag Evidence_Audio;
	extern UWGAMEPLAY_API FNativeGameplayTag Evidence_Visual;
	extern UWGAMEPLAY_API FNativeGameplayTag Evidence_Writing;
	extern UWGAMEPLAY_API FNativeGameplayTag Evidence_DOTS;

	// ========== Horror AI State Tags ==========
	extern UWGAMEPLAY_API FNativeGameplayTag HorrorAI_Idle;
	extern UWGAMEPLAY_API FNativeGameplayTag HorrorAI_Patrol;
	extern UWGAMEPLAY_API FNativeGameplayTag HorrorAI_Investigate;
	extern UWGAMEPLAY_API FNativeGameplayTag HorrorAI_Chase;
	extern UWGAMEPLAY_API FNativeGameplayTag HorrorAI_Search;
	extern UWGAMEPLAY_API FNativeGameplayTag HorrorAI_Retreat;
	extern UWGAMEPLAY_API FNativeGameplayTag HorrorAI_Backstage;
	extern UWGAMEPLAY_API FNativeGameplayTag HorrorAI_Hunt;

	// ========== Darkness Level Tags ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Darkness_Bright;
	extern UWGAMEPLAY_API FNativeGameplayTag Darkness_Dim;
	extern UWGAMEPLAY_API FNativeGameplayTag Darkness_Dark;
	extern UWGAMEPLAY_API FNativeGameplayTag Darkness_PitchBlack;

	// ========== Horror Threat Type Tags ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Threat_Ghost;
	extern UWGAMEPLAY_API FNativeGameplayTag Threat_Monster;
	extern UWGAMEPLAY_API FNativeGameplayTag Threat_Stalker;
	extern UWGAMEPLAY_API FNativeGameplayTag Threat_Environmental;
	extern UWGAMEPLAY_API FNativeGameplayTag Threat_Psychological;
}
