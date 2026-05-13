// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWCrowdTags — Gameplay tags for RTS-style crowd / formation / selection state.
 *
 * Follows the UW.* prefix convention. All tags declared here live in the UWAI
 * module (UWAI_API export). The defining UE_DEFINE_GAMEPLAY_TAG entries live in
 * Private/Crowd/UWCrowdTags.cpp.
 *
 * Usage: #include "Crowd/UWCrowdTags.h" then use UWCrowdTags::Formation_Line, etc.
 */
namespace UWCrowdTags
{
	// ========== Formation Shape Tags (UW.Crowd.Formation.*) ==========
	// Mirror the EUWCrowdFormationType enum entries on the gameplay-tag side
	// so designers can pick formation shapes from a tag picker (data assets,
	// behavior trees, RPAI actions) without referencing the C++ enum directly.
	extern UWAI_API FNativeGameplayTag Formation_Line;
	extern UWAI_API FNativeGameplayTag Formation_Wedge;
	extern UWAI_API FNativeGameplayTag Formation_Box;
	extern UWAI_API FNativeGameplayTag Formation_Column;
	extern UWAI_API FNativeGameplayTag Formation_Free;

	// ========== Behavior Stance Tags (UW.Crowd.Behavior.*) ==========
	// Applied to AUWCrowdComponent owners via SetStanceTag() to coarsely
	// modulate target-selection and engagement logic. Distinct from per-NPC
	// personality tags — these reflect explicit player commands.
	extern UWAI_API FNativeGameplayTag Behavior_Aggressive;
	extern UWAI_API FNativeGameplayTag Behavior_Defensive;
	extern UWAI_API FNativeGameplayTag Behavior_HoldGround;

	// ========== Selection State Tags (UW.Crowd.Selection.*) ==========
	// Set by UWCrowdSelectionComponent (box-select) or by Lua RTS scripts.
	// The Selected tag is per-unit; PartySquad is shared by all members of a
	// player-issued group command and lets the UI render the unit roster.
	extern UWAI_API FNativeGameplayTag Selection_Selected;
	extern UWAI_API FNativeGameplayTag Selection_PartySquad;
}
