// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GameModes/UWScoreTypes.h"
#include "Core/UWGameplayTags.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

// --- FUWScoreEventData tests ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScoreEventCreation,
	"UEWorlds.Gameplay.GameModes.ScoreEventCreation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FScoreEventCreation::RunTest(const FString& Parameters)
{
	FUWScoreEventData Event;
	Event.EventType = FGameplayTag::RequestGameplayTag(TEXT("UW.Score.Kill"));
	Event.Points = 100;
	Event.Multiplier = 2.0f;

	TestTrue(TEXT("EventType tag is valid"), Event.EventType.IsValid());
	TestEqual(TEXT("Points set correctly"), Event.Points, 100);
	TestEqual(TEXT("Multiplier set correctly"), Event.Multiplier, 2.0f);
	TestTrue(TEXT("EventType matches Kill tag"), Event.EventType.MatchesTag(
		FGameplayTag::RequestGameplayTag(TEXT("UW.Score.Kill"))));

	return true;
}

// --- FUWScoreEventData defaults ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScoreEventDefaults,
	"UEWorlds.Gameplay.GameModes.ScoreEventDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FScoreEventDefaults::RunTest(const FString& Parameters)
{
	FUWScoreEventData Event;
	TestEqual(TEXT("Default points is 0"), Event.Points, 0);
	TestEqual(TEXT("Default multiplier is 1.0"), Event.Multiplier, 1.0f);
	TestEqual(TEXT("Default timestamp is 0"), Event.Timestamp, 0.0f);
	TestFalse(TEXT("Default EventType is invalid"), Event.EventType.IsValid());
	TestFalse(TEXT("Default Instigator is null"), Event.Instigator.IsValid());
	TestFalse(TEXT("Default Victim is null"), Event.Victim.IsValid());

	return true;
}

// --- FUWScoreEventData context tags ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScoreEventContextTags,
	"UEWorlds.Gameplay.GameModes.ScoreEventContextTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FScoreEventContextTags::RunTest(const FString& Parameters)
{
	FUWScoreEventData Event;
	Event.EventType = FGameplayTag::RequestGameplayTag(TEXT("UW.Score.Kill"));
	Event.ContextTags.AddTag(FGameplayTag::RequestGameplayTag(TEXT("UW.Context.Kill.Headshot")));

	TestTrue(TEXT("Has headshot context"), Event.ContextTags.HasTag(
		FGameplayTag::RequestGameplayTag(TEXT("UW.Context.Kill.Headshot"))));

	return true;
}

// --- FUWPlayerStats ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerStatsKDRatio,
	"UEWorlds.Gameplay.GameModes.PlayerStatsKDRatio",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FPlayerStatsKDRatio::RunTest(const FString& Parameters)
{
	FUWPlayerStats Stats;
	Stats.Kills = 10;
	Stats.Deaths = 5;
	TestEqual(TEXT("10/5 KD = 2.0"), Stats.GetKDRatio(), 2.0f);

	FUWPlayerStats ZeroDeaths;
	ZeroDeaths.Kills = 7;
	ZeroDeaths.Deaths = 0;
	TestEqual(TEXT("7/0 KD = 7.0 (no deaths)"), ZeroDeaths.GetKDRatio(), 7.0f);

	FUWPlayerStats ZeroKills;
	ZeroKills.Kills = 0;
	ZeroKills.Deaths = 3;
	TestEqual(TEXT("0/3 KD = 0.0"), ZeroKills.GetKDRatio(), 0.0f);

	return true;
}

// --- FUWPlayerStats::Reset ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPlayerStatsReset,
	"UEWorlds.Gameplay.GameModes.PlayerStatsReset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FPlayerStatsReset::RunTest(const FString& Parameters)
{
	FUWPlayerStats Stats;
	Stats.Score = 500;
	Stats.Kills = 10;
	Stats.Deaths = 3;
	Stats.Assists = 5;
	Stats.Suicides = 1;
	Stats.Teamkills = 2;
	Stats.Headshots = 4;
	Stats.CurrentStreak = 3;
	Stats.BestStreak = 7;
	Stats.DamageDealt = 1500.0f;
	Stats.DamageReceived = 800.0f;

	Stats.Reset();

	TestEqual(TEXT("Score reset"), Stats.Score, 0);
	TestEqual(TEXT("Kills reset"), Stats.Kills, 0);
	TestEqual(TEXT("Deaths reset"), Stats.Deaths, 0);
	TestEqual(TEXT("Assists reset"), Stats.Assists, 0);
	TestEqual(TEXT("Suicides reset"), Stats.Suicides, 0);
	TestEqual(TEXT("Teamkills reset"), Stats.Teamkills, 0);
	TestEqual(TEXT("Headshots reset"), Stats.Headshots, 0);
	TestEqual(TEXT("CurrentStreak reset"), Stats.CurrentStreak, 0);
	TestEqual(TEXT("BestStreak reset"), Stats.BestStreak, 0);
	TestEqual(TEXT("DamageDealt reset"), Stats.DamageDealt, 0.0f);
	TestEqual(TEXT("DamageReceived reset"), Stats.DamageReceived, 0.0f);

	return true;
}

// --- FUWTeamStats::Reset ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTeamStatsReset,
	"UEWorlds.Gameplay.GameModes.TeamStatsReset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTeamStatsReset::RunTest(const FString& Parameters)
{
	FUWTeamStats Stats;
	Stats.TeamId = UWTeam::Team1;
	Stats.Score = 200;
	Stats.Kills = 15;
	Stats.Deaths = 10;
	Stats.ObjectivesCaptured = 3;
	Stats.RoundWins = 2;

	Stats.Reset();

	TestEqual(TEXT("Score reset"), Stats.Score, 0);
	TestEqual(TEXT("Kills reset"), Stats.Kills, 0);
	TestEqual(TEXT("Deaths reset"), Stats.Deaths, 0);
	TestEqual(TEXT("Objectives reset"), Stats.ObjectivesCaptured, 0);
	TestEqual(TEXT("RoundWins reset"), Stats.RoundWins, 0);
	// TeamId should NOT be reset by Reset()
	TestEqual(TEXT("TeamId preserved"), Stats.TeamId, UWTeam::Team1);

	return true;
}

// --- UWTeam constants ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTeamConstantsValid,
	"UEWorlds.Gameplay.GameModes.TeamConstants",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTeamConstantsValid::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("None is 0"), UWTeam::None, 0);
	TestEqual(TEXT("Spectator is 255"), UWTeam::Spectator, 255);
	TestEqual(TEXT("Team1 is 1"), UWTeam::Team1, 1);
	TestEqual(TEXT("Team2 is 2"), UWTeam::Team2, 2);
	TestEqual(TEXT("Team3 is 3"), UWTeam::Team3, 3);
	TestEqual(TEXT("Team4 is 4"), UWTeam::Team4, 4);

	TestTrue(TEXT("Team1 is valid"), UWTeam::IsValidTeam(UWTeam::Team1));
	TestTrue(TEXT("Team4 is valid"), UWTeam::IsValidTeam(UWTeam::Team4));
	TestFalse(TEXT("None is not valid"), UWTeam::IsValidTeam(UWTeam::None));
	TestFalse(TEXT("Spectator is not valid"), UWTeam::IsValidTeam(UWTeam::Spectator));

	return true;
}

// --- FUWScoreConfig defaults ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScoreConfigDefaults,
	"UEWorlds.Gameplay.GameModes.ScoreConfigDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FScoreConfigDefaults::RunTest(const FString& Parameters)
{
	FUWScoreConfig Config;
	TestEqual(TEXT("Kill points default"), Config.KillPoints, 100);
	TestEqual(TEXT("Assist points default"), Config.AssistPoints, 25);
	TestEqual(TEXT("Death penalty default"), Config.DeathPenalty, 0);
	TestEqual(TEXT("Suicide penalty default"), Config.SuicidePenalty, 50);
	TestEqual(TEXT("Teamkill penalty default"), Config.TeamkillPenalty, 100);
	TestEqual(TEXT("Headshot bonus default"), Config.HeadshotBonus, 25);
	TestEqual(TEXT("FirstBlood bonus default"), Config.FirstBloodBonus, 50);
	TestEqual(TEXT("MultiKill bonus default"), Config.MultiKillBonus, 25);
	TestEqual(TEXT("ObjectiveCapture default"), Config.ObjectiveCapturePoints, 200);
	TestEqual(TEXT("ObjectiveDefend default"), Config.ObjectiveDefendPoints, 100);

	// Verify default streak bonuses
	TestTrue(TEXT("5-streak bonus exists"), Config.StreakBonuses.Contains(5));
	TestTrue(TEXT("10-streak bonus exists"), Config.StreakBonuses.Contains(10));
	TestTrue(TEXT("15-streak bonus exists"), Config.StreakBonuses.Contains(15));
	TestTrue(TEXT("20-streak bonus exists"), Config.StreakBonuses.Contains(20));
	TestEqual(TEXT("5-streak is 50"), Config.StreakBonuses[5], 50);
	TestEqual(TEXT("10-streak is 100"), Config.StreakBonuses[10], 100);

	return true;
}

// --- Team assignment balancing (pure logic test) ---

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTeamAssignmentBasic,
	"UEWorlds.Gameplay.GameModes.TeamAssignmentBalancing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTeamAssignmentBasic::RunTest(const FString& Parameters)
{
	// Verify team distribution logic: with 2 teams, players should alternate
	TArray<int32> TeamCounts;
	TeamCounts.SetNum(2);
	TeamCounts[0] = 0;
	TeamCounts[1] = 0;

	// Simulate auto-balance: always pick smallest team
	for (int32 i = 0; i < 10; ++i)
	{
		int32 BestTeam = 0;
		for (int32 t = 1; t < TeamCounts.Num(); ++t)
		{
			if (TeamCounts[t] < TeamCounts[BestTeam])
			{
				BestTeam = t;
			}
		}
		TeamCounts[BestTeam]++;
	}

	TestEqual(TEXT("Team 0 has 5 players"), TeamCounts[0], 5);
	TestEqual(TEXT("Team 1 has 5 players"), TeamCounts[1], 5);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
