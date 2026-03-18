// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWGameModeTags — Tags for game mode identification, configuration, and genre classification.
 * Used by game modes, matchmaking, mode selection UI, and content gating.
 */
namespace UWTags
{
	// ========== Game Mode Types ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Deathmatch;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_TeamDeathmatch;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_CaptureTheFlag;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_KingOfTheHill;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Elimination;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Race;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Survival;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Creator;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Sandbox;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Horror;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Puzzle;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Platformer;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Social;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Exploration;
	extern UWGAMEPLAY_API FNativeGameplayTag Mode_Custom;

	// ========== Genre Tags ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Action;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Adventure;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_RPG;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Shooter;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Puzzle;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Platformer;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Racing;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Horror;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Survival;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Simulation;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Social;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Sports;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Strategy;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_Sandbox;
	extern UWGAMEPLAY_API FNativeGameplayTag Genre_MMO;

	// ========== Match State Tags ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Match_WaitingForPlayers;
	extern UWGAMEPLAY_API FNativeGameplayTag Match_Warmup;
	extern UWGAMEPLAY_API FNativeGameplayTag Match_Countdown;
	extern UWGAMEPLAY_API FNativeGameplayTag Match_InProgress;
	extern UWGAMEPLAY_API FNativeGameplayTag Match_Overtime;
	extern UWGAMEPLAY_API FNativeGameplayTag Match_Ended;
	extern UWGAMEPLAY_API FNativeGameplayTag Match_Paused;

	// ========== Wave/Survival Tags ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Wave_Active;
	extern UWGAMEPLAY_API FNativeGameplayTag Wave_Rest;
	extern UWGAMEPLAY_API FNativeGameplayTag Wave_Boss;
	extern UWGAMEPLAY_API FNativeGameplayTag Wave_Complete;
	extern UWGAMEPLAY_API FNativeGameplayTag Wave_Defeat;

	// ========== Difficulty Tags ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Difficulty_Easy;
	extern UWGAMEPLAY_API FNativeGameplayTag Difficulty_Normal;
	extern UWGAMEPLAY_API FNativeGameplayTag Difficulty_Hard;
	extern UWGAMEPLAY_API FNativeGameplayTag Difficulty_Nightmare;
	extern UWGAMEPLAY_API FNativeGameplayTag Difficulty_Custom;

	// ========== Player Role Tags ==========
	extern UWGAMEPLAY_API FNativeGameplayTag Role_Player;
	extern UWGAMEPLAY_API FNativeGameplayTag Role_Spectator;
	extern UWGAMEPLAY_API FNativeGameplayTag Role_Creator;
	extern UWGAMEPLAY_API FNativeGameplayTag Role_Admin;
	extern UWGAMEPLAY_API FNativeGameplayTag Role_NPC;
}
