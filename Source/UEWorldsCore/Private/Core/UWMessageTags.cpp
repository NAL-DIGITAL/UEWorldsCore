// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWMessageTags.h"

namespace UWTags
{
	// Combat Messages
	UE_DEFINE_GAMEPLAY_TAG(Message_Kill, "UW.Message.Kill");
	UE_DEFINE_GAMEPLAY_TAG(Message_Kill_Headshot, "UW.Message.Kill.Headshot");
	UE_DEFINE_GAMEPLAY_TAG(Message_Kill_MultiKill, "UW.Message.Kill.MultiKill");
	UE_DEFINE_GAMEPLAY_TAG(Message_Kill_Streak, "UW.Message.Kill.Streak");
	UE_DEFINE_GAMEPLAY_TAG(Message_Kill_StreakEnded, "UW.Message.Kill.StreakEnded");
	UE_DEFINE_GAMEPLAY_TAG(Message_Kill_FirstBlood, "UW.Message.Kill.FirstBlood");
	UE_DEFINE_GAMEPLAY_TAG(Message_Death, "UW.Message.Death");
	UE_DEFINE_GAMEPLAY_TAG(Message_Assist, "UW.Message.Assist");
	UE_DEFINE_GAMEPLAY_TAG(Message_Damage, "UW.Message.Damage");

	// Score Messages
	UE_DEFINE_GAMEPLAY_TAG(Message_Score, "UW.Message.Score");
	UE_DEFINE_GAMEPLAY_TAG(Message_Score_Team, "UW.Message.Score.Team");
	UE_DEFINE_GAMEPLAY_TAG(Message_Score_Player, "UW.Message.Score.Player");

	// Match Flow Messages
	UE_DEFINE_GAMEPLAY_TAG(Message_Match, "UW.Message.Match");
	UE_DEFINE_GAMEPLAY_TAG(Message_Match_StateChanged, "UW.Message.Match.StateChanged");
	UE_DEFINE_GAMEPLAY_TAG(Message_Match_Started, "UW.Message.Match.Started");
	UE_DEFINE_GAMEPLAY_TAG(Message_Match_Ended, "UW.Message.Match.Ended");
	UE_DEFINE_GAMEPLAY_TAG(Message_Match_RoundStarted, "UW.Message.Match.RoundStarted");
	UE_DEFINE_GAMEPLAY_TAG(Message_Match_RoundEnded, "UW.Message.Match.RoundEnded");

	// Objective Messages
	UE_DEFINE_GAMEPLAY_TAG(Message_Objective, "UW.Message.Objective");
	UE_DEFINE_GAMEPLAY_TAG(Message_Objective_Captured, "UW.Message.Objective.Captured");
	UE_DEFINE_GAMEPLAY_TAG(Message_Objective_Lost, "UW.Message.Objective.Lost");
	UE_DEFINE_GAMEPLAY_TAG(Message_Objective_Contested, "UW.Message.Objective.Contested");

	// CTF Messages
	UE_DEFINE_GAMEPLAY_TAG(Message_Flag, "UW.Message.Flag");
	UE_DEFINE_GAMEPLAY_TAG(Message_Flag_PickedUp, "UW.Message.Flag.PickedUp");
	UE_DEFINE_GAMEPLAY_TAG(Message_Flag_Dropped, "UW.Message.Flag.Dropped");
	UE_DEFINE_GAMEPLAY_TAG(Message_Flag_Captured, "UW.Message.Flag.Captured");
	UE_DEFINE_GAMEPLAY_TAG(Message_Flag_Returned, "UW.Message.Flag.Returned");

	// Race Messages
	UE_DEFINE_GAMEPLAY_TAG(Message_Race, "UW.Message.Race");
	UE_DEFINE_GAMEPLAY_TAG(Message_Race_Countdown, "UW.Message.Race.Countdown");
	UE_DEFINE_GAMEPLAY_TAG(Message_Race_Started, "UW.Message.Race.Started");
	UE_DEFINE_GAMEPLAY_TAG(Message_Race_Checkpoint, "UW.Message.Race.Checkpoint");
	UE_DEFINE_GAMEPLAY_TAG(Message_Race_LapCompleted, "UW.Message.Race.LapCompleted");
	UE_DEFINE_GAMEPLAY_TAG(Message_Race_Finished, "UW.Message.Race.Finished");
	UE_DEFINE_GAMEPLAY_TAG(Message_Race_PositionChanged, "UW.Message.Race.PositionChanged");

	// Wave/Survival Messages
	UE_DEFINE_GAMEPLAY_TAG(Message_Wave, "UW.Message.Wave");
	UE_DEFINE_GAMEPLAY_TAG(Message_Wave_Started, "UW.Message.Wave.Started");
	UE_DEFINE_GAMEPLAY_TAG(Message_Wave_Cleared, "UW.Message.Wave.Cleared");
	UE_DEFINE_GAMEPLAY_TAG(Message_Wave_BossSpawned, "UW.Message.Wave.BossSpawned");

	// Player Messages
	UE_DEFINE_GAMEPLAY_TAG(Message_Player, "UW.Message.Player");
	UE_DEFINE_GAMEPLAY_TAG(Message_Player_Joined, "UW.Message.Player.Joined");
	UE_DEFINE_GAMEPLAY_TAG(Message_Player_Left, "UW.Message.Player.Left");
	UE_DEFINE_GAMEPLAY_TAG(Message_Player_TeamChanged, "UW.Message.Player.TeamChanged");
	UE_DEFINE_GAMEPLAY_TAG(Message_Player_Spawned, "UW.Message.Player.Spawned");
	UE_DEFINE_GAMEPLAY_TAG(Message_Player_Eliminated, "UW.Message.Player.Eliminated");

	// Economy/TD Messages
	UE_DEFINE_GAMEPLAY_TAG(Message_Economy, "UW.Message.Economy");
	UE_DEFINE_GAMEPLAY_TAG(Message_Economy_GoldChanged, "UW.Message.Economy.GoldChanged");
	UE_DEFINE_GAMEPLAY_TAG(Message_Economy_LivesChanged, "UW.Message.Economy.LivesChanged");
}
