// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "NativeGameplayTags.h"

/**
 * UWMessageTags — Channel tags for UUWGameplayMessageSubsystem.
 *
 * Hierarchy: UW.Message.{Domain}.{Detail}
 * Listeners on parent tags receive messages from child tags.
 * E.g., listening on UW.Message.Kill gets UW.Message.Kill.Headshot too.
 */
namespace UWTags
{
	// ========== Combat Messages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Kill;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Kill_Headshot;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Kill_MultiKill;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Kill_Streak;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Kill_StreakEnded;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Kill_FirstBlood;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Death;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Assist;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Damage;

	// ========== Score Messages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Score;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Score_Team;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Score_Player;

	// ========== Match Flow Messages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Match;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Match_StateChanged;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Match_Started;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Match_Ended;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Match_RoundStarted;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Match_RoundEnded;

	// ========== Objective Messages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Objective;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Objective_Captured;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Objective_Lost;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Objective_Contested;

	// ========== CTF Messages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Flag;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Flag_PickedUp;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Flag_Dropped;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Flag_Captured;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Flag_Returned;

	// ========== Race Messages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Race;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Race_Countdown;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Race_Started;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Race_Checkpoint;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Race_LapCompleted;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Race_Finished;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Race_PositionChanged;

	// ========== Wave/Survival Messages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Wave;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Wave_Started;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Wave_Cleared;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Wave_BossSpawned;

	// ========== Player Messages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Player;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Player_Joined;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Player_Left;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Player_TeamChanged;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Player_Spawned;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Player_Eliminated;

	// ========== Economy/TD Messages ==========
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Economy;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Economy_GoldChanged;
	extern UEWORLDSCORE_API FNativeGameplayTag Message_Economy_LivesChanged;
}
