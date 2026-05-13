// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWAffinityTags — tags for NPC affinity levels and the actions that modify them.
 * Levels are sortable brackets (Stranger < Acquaintance < ...).
 * Action tags identify *why* affinity changed and are stored in the history log.
 */
namespace UWTags
{
	// ========== Affinity Levels (brackets) ==========
	extern UWSOCIAL_API FNativeGameplayTag Affinity_Level_Stranger;
	extern UWSOCIAL_API FNativeGameplayTag Affinity_Level_Acquaintance;
	extern UWSOCIAL_API FNativeGameplayTag Affinity_Level_Friend;
	extern UWSOCIAL_API FNativeGameplayTag Affinity_Level_CloseFriend;
	extern UWSOCIAL_API FNativeGameplayTag Affinity_Level_Lover;
	extern UWSOCIAL_API FNativeGameplayTag Affinity_Level_Rival;

	// ========== Affinity Actions (history entries) ==========
	extern UWSOCIAL_API FNativeGameplayTag Affinity_Action_GaveGift;
	extern UWSOCIAL_API FNativeGameplayTag Affinity_Action_CompletedQuest;
	extern UWSOCIAL_API FNativeGameplayTag Affinity_Action_Insulted;
}
