// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWQuestTags — Tags for quest types, objective types, reward categories, and quest states.
 * Used by UUWQuestComponent and by QuestGen/UWQuestGenTags.h. (UUWQuestGeneratorSubsystem,
 * the third consumer this line used to name, was deleted as dead code on 2026-09-08.)
 */
namespace UWTags
{
	// ========== Quest Types ==========
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Main;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Side;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Daily;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Weekly;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Bounty;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Tutorial;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Challenge;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Faction;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Event;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Dynamic;
	extern UWPROGRESSION_API FNativeGameplayTag Quest_Hidden;

	// ========== Objective Types ==========
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Kill;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Collect;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Deliver;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Escort;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Defend;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Explore;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Talk;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Craft;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Build;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Reach;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Survive;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Puzzle;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Race;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Photograph;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Harvest;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Trade;
	extern UWPROGRESSION_API FNativeGameplayTag Objective_Custom;

	// ========== Reward Types ==========
	extern UWPROGRESSION_API FNativeGameplayTag Reward_XP;
	extern UWPROGRESSION_API FNativeGameplayTag Reward_Gold;
	extern UWPROGRESSION_API FNativeGameplayTag Reward_Item;
	extern UWPROGRESSION_API FNativeGameplayTag Reward_Reputation;
	extern UWPROGRESSION_API FNativeGameplayTag Reward_Ability;
	extern UWPROGRESSION_API FNativeGameplayTag Reward_Cosmetic;
	extern UWPROGRESSION_API FNativeGameplayTag Reward_Title;
	extern UWPROGRESSION_API FNativeGameplayTag Reward_Blueprint;
	extern UWPROGRESSION_API FNativeGameplayTag Reward_Currency;

	// ========== Quest State ==========
	extern UWPROGRESSION_API FNativeGameplayTag QuestState_Available;
	extern UWPROGRESSION_API FNativeGameplayTag QuestState_Active;
	extern UWPROGRESSION_API FNativeGameplayTag QuestState_Completed;
	extern UWPROGRESSION_API FNativeGameplayTag QuestState_Failed;
	extern UWPROGRESSION_API FNativeGameplayTag QuestState_Abandoned;
	extern UWPROGRESSION_API FNativeGameplayTag QuestState_Locked;

	// ========== Quest Difficulty ==========
	extern UWPROGRESSION_API FNativeGameplayTag QuestDifficulty_Trivial;
	extern UWPROGRESSION_API FNativeGameplayTag QuestDifficulty_Easy;
	extern UWPROGRESSION_API FNativeGameplayTag QuestDifficulty_Normal;
	extern UWPROGRESSION_API FNativeGameplayTag QuestDifficulty_Hard;
	extern UWPROGRESSION_API FNativeGameplayTag QuestDifficulty_Elite;
	extern UWPROGRESSION_API FNativeGameplayTag QuestDifficulty_Legendary;
}
