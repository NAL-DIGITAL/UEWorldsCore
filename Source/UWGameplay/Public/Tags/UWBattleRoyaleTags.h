// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWBattleRoyaleTags — Tags for Battle Royale game mode phases, loot tiers, and events.
 */
namespace UWTags
{
	// ========== BR Mode ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_BattleRoyale;

	// ========== BR Phase ==========
	extern UWGAMEPLAY_API FNativeGameplayTag BR_Warmup;
	extern UWGAMEPLAY_API FNativeGameplayTag BR_Drop;
	extern UWGAMEPLAY_API FNativeGameplayTag BR_Playing;
	extern UWGAMEPLAY_API FNativeGameplayTag BR_Final;
	extern UWGAMEPLAY_API FNativeGameplayTag BR_GameOver;

	// ========== Loot Tiers ==========
	extern UWGAMEPLAY_API FNativeGameplayTag LootTier_Common;
	extern UWGAMEPLAY_API FNativeGameplayTag LootTier_Uncommon;
	extern UWGAMEPLAY_API FNativeGameplayTag LootTier_Rare;
	extern UWGAMEPLAY_API FNativeGameplayTag LootTier_Epic;
	extern UWGAMEPLAY_API FNativeGameplayTag LootTier_Legendary;

	// ========== BR Events ==========
	extern UWGAMEPLAY_API FNativeGameplayTag BREvent_ZoneShrink;
	extern UWGAMEPLAY_API FNativeGameplayTag BREvent_AirDrop;
	extern UWGAMEPLAY_API FNativeGameplayTag BREvent_FinalCircle;
}
