// Copyright NALWorlds Team. All Rights Reserved.

#include "Tags/UWGameModeTags.h"

namespace UWTags
{
	// Game Mode Types
	UE_DEFINE_GAMEPLAY_TAG(Mode_Deathmatch, "UW.Mode.Deathmatch");
	UE_DEFINE_GAMEPLAY_TAG(Mode_TeamDeathmatch, "UW.Mode.TeamDeathmatch");
	UE_DEFINE_GAMEPLAY_TAG(Mode_CaptureTheFlag, "UW.Mode.CaptureTheFlag");
	UE_DEFINE_GAMEPLAY_TAG(Mode_KingOfTheHill, "UW.Mode.KingOfTheHill");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Elimination, "UW.Mode.Elimination");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Race, "UW.Mode.Race");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Survival, "UW.Mode.Survival");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Creator, "UW.Mode.Creator");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Sandbox, "UW.Mode.Sandbox");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Horror, "UW.Mode.Horror");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Puzzle, "UW.Mode.Puzzle");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Platformer, "UW.Mode.Platformer");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Social, "UW.Mode.Social");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Exploration, "UW.Mode.Exploration");
	UE_DEFINE_GAMEPLAY_TAG(Mode_Custom, "UW.Mode.Custom");

	// Genre Tags
	UE_DEFINE_GAMEPLAY_TAG(Genre_Action, "UW.Genre.Action");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Adventure, "UW.Genre.Adventure");
	UE_DEFINE_GAMEPLAY_TAG(Genre_RPG, "UW.Genre.RPG");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Shooter, "UW.Genre.Shooter");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Puzzle, "UW.Genre.Puzzle");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Platformer, "UW.Genre.Platformer");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Racing, "UW.Genre.Racing");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Horror, "UW.Genre.Horror");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Survival, "UW.Genre.Survival");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Simulation, "UW.Genre.Simulation");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Social, "UW.Genre.Social");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Sports, "UW.Genre.Sports");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Strategy, "UW.Genre.Strategy");
	UE_DEFINE_GAMEPLAY_TAG(Genre_Sandbox, "UW.Genre.Sandbox");
	UE_DEFINE_GAMEPLAY_TAG(Genre_MMO, "UW.Genre.MMO");

	// Match State Tags
	UE_DEFINE_GAMEPLAY_TAG(Match_WaitingForPlayers, "UW.Match.WaitingForPlayers");
	UE_DEFINE_GAMEPLAY_TAG(Match_Warmup, "UW.Match.Warmup");
	UE_DEFINE_GAMEPLAY_TAG(Match_Countdown, "UW.Match.Countdown");
	UE_DEFINE_GAMEPLAY_TAG(Match_InProgress, "UW.Match.InProgress");
	UE_DEFINE_GAMEPLAY_TAG(Match_Overtime, "UW.Match.Overtime");
	UE_DEFINE_GAMEPLAY_TAG(Match_Ended, "UW.Match.Ended");
	UE_DEFINE_GAMEPLAY_TAG(Match_Paused, "UW.Match.Paused");

	// Wave/Survival Tags
	UE_DEFINE_GAMEPLAY_TAG(Wave_Active, "UW.Wave.Active");
	UE_DEFINE_GAMEPLAY_TAG(Wave_Rest, "UW.Wave.Rest");
	UE_DEFINE_GAMEPLAY_TAG(Wave_Boss, "UW.Wave.Boss");
	UE_DEFINE_GAMEPLAY_TAG(Wave_Complete, "UW.Wave.Complete");
	UE_DEFINE_GAMEPLAY_TAG(Wave_Defeat, "UW.Wave.Defeat");

	// Difficulty Tags
	UE_DEFINE_GAMEPLAY_TAG(Difficulty_Easy, "UW.Difficulty.Easy");
	UE_DEFINE_GAMEPLAY_TAG(Difficulty_Normal, "UW.Difficulty.Normal");
	UE_DEFINE_GAMEPLAY_TAG(Difficulty_Hard, "UW.Difficulty.Hard");
	UE_DEFINE_GAMEPLAY_TAG(Difficulty_Nightmare, "UW.Difficulty.Nightmare");
	UE_DEFINE_GAMEPLAY_TAG(Difficulty_Custom, "UW.Difficulty.Custom");

	// Player Role Tags
	UE_DEFINE_GAMEPLAY_TAG(Role_Player, "UW.Role.Player");
	UE_DEFINE_GAMEPLAY_TAG(Role_Spectator, "UW.Role.Spectator");
	UE_DEFINE_GAMEPLAY_TAG(Role_Creator, "UW.Role.Creator");
	UE_DEFINE_GAMEPLAY_TAG(Role_Admin, "UW.Role.Admin");
	UE_DEFINE_GAMEPLAY_TAG(Role_NPC, "UW.Role.NPC");
}
