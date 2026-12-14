// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWQuestGenTags — Native gameplay tags for procedural quest generation.
 *
 * Motifs describe the structural intent of a generated quest (Kill / Gather /
 * Deliver / Escort / Defend / Investigate / Explore) as described in
 * "Towards Procedural Quest Generation". Difficulty tags are used by the
 * UWQuestGenSubsystem to scale objective counts and rewards.
 *
 * These tags are independent of (but complementary to) the older UW.Objective.*
 * tags from UWQuestTags.h — Motif tags annotate the entire quest, while
 * UW.Objective.* tags annotate a single objective of the live quest runtime
 * (FUWQuestObjective). They previously named FUWGeneratedObjective, deleted 2026-09-08.
 */
namespace UWTags
{
	// ========== Quest Motifs (structural templates) ==========
	extern UWPROGRESSION_API FNativeGameplayTag QuestMotif_Kill;
	extern UWPROGRESSION_API FNativeGameplayTag QuestMotif_Gather;
	extern UWPROGRESSION_API FNativeGameplayTag QuestMotif_Deliver;
	extern UWPROGRESSION_API FNativeGameplayTag QuestMotif_Escort;
	extern UWPROGRESSION_API FNativeGameplayTag QuestMotif_Defend;
	extern UWPROGRESSION_API FNativeGameplayTag QuestMotif_Investigate;
	extern UWPROGRESSION_API FNativeGameplayTag QuestMotif_Explore;

	// ========== Generated Quest Difficulty Bands ==========
	extern UWPROGRESSION_API FNativeGameplayTag QuestGenDifficulty_Easy;
	extern UWPROGRESSION_API FNativeGameplayTag QuestGenDifficulty_Normal;
	extern UWPROGRESSION_API FNativeGameplayTag QuestGenDifficulty_Hard;
	extern UWPROGRESSION_API FNativeGameplayTag QuestGenDifficulty_Epic;
}
