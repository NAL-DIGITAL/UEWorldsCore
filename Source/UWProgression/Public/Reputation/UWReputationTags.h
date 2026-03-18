// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * Centralized reputation/faction gameplay tag declarations for the UWProgression module.
 *
 * Tags follow the UW.Domain.Subdomain.Leaf convention (PascalCase, 3-4 segments).
 * Declared as extern FNativeGameplayTag, defined in UWReputationTags.cpp.
 *
 * Usage: #include "Reputation/UWReputationTags.h" then use UWTags::Faction_Guards etc.
 */
namespace UWTags
{
	// ===== Faction Identity Tags =====
	// Used as FactionTag in FUWFactionDefinition and as keys in reputation maps.

	extern UWPROGRESSION_API FNativeGameplayTag Faction_Guards;
	extern UWPROGRESSION_API FNativeGameplayTag Faction_ThievesGuild;
	extern UWPROGRESSION_API FNativeGameplayTag Faction_Merchants;
	extern UWPROGRESSION_API FNativeGameplayTag Faction_Nobility;
	extern UWPROGRESSION_API FNativeGameplayTag Faction_Wilderness;
	extern UWPROGRESSION_API FNativeGameplayTag Faction_Undead;
	extern UWPROGRESSION_API FNativeGameplayTag Faction_Scholars;
	extern UWPROGRESSION_API FNativeGameplayTag Faction_Pirates;

	// ===== Reputation Tier Tags =====
	// Can be applied as gameplay tags on actors for tag-based queries.

	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Tier_Hostile;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Tier_Unfriendly;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Tier_Neutral;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Tier_Friendly;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Tier_Honored;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Tier_Exalted;

	// ===== Reputation Source Tags =====
	// Describe why reputation changed — useful for UI history and analytics.

	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Source_Quest;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Source_Kill;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Source_Trade;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Source_Discovery;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Source_Dialogue;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Source_Gift;
	extern UWPROGRESSION_API FNativeGameplayTag Reputation_Source_Crime;
}
