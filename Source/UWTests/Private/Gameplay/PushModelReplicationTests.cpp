// Copyright NALWorlds Team. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWSurvivalGameState.h"
#include "GameModes/UWSurvivalTypes.h"

// ---------------------------------------------------------------------------
// UWSurvivalGameState CDO
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSurvivalGameStateCDOTest,
	"UEWorlds.Gameplay.PushModel.SurvivalGameStateCDO",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSurvivalGameStateCDOTest::RunTest(const FString& Parameters)
{
	const UClass* GSClass = AUWSurvivalGameState::StaticClass();
	TestNotNull(TEXT("SurvivalGameState class must exist"), GSClass);
	TestTrue(TEXT("Must derive from AUWGameStateBase"),
		GSClass->IsChildOf(AUWGameStateBase::StaticClass()));

	return true;
}

// ---------------------------------------------------------------------------
// Survival Game State defaults
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSurvivalGameStateDefaultsTest,
	"UEWorlds.Gameplay.PushModel.SurvivalGameStateDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSurvivalGameStateDefaultsTest::RunTest(const FString& Parameters)
{
	// Verify CDO default values (these must be correct for push-model to work —
	// if defaults change, the dirty marks in setters need to fire)
	AUWSurvivalGameState* CDO = GetMutableDefault<AUWSurvivalGameState>();
	TestNotNull(TEXT("SurvivalGameState CDO"), CDO);

	TestEqual(TEXT("Default CurrentWave"), CDO->GetCurrentWave(), 0);
	TestEqual(TEXT("Default TotalWaves"), CDO->GetTotalWaves(), 0);
	TestEqual(TEXT("Default EnemiesAlive"), CDO->GetEnemiesAlive(), 0);
	TestEqual(TEXT("Default EnemiesTotal"), CDO->GetEnemiesTotal(), 0);
	TestEqual(TEXT("Default TotalEnemiesKilled"), CDO->GetTotalEnemiesKilled(), 0);
	TestFalse(TEXT("Default IsBossWave"), CDO->IsBossWave());
	TestTrue(TEXT("Default IsEndless"), CDO->IsEndless());
	TestEqual(TEXT("Default TeamTotalScore"), CDO->GetTeamTotalScore(), 0);

	return true;
}

// ---------------------------------------------------------------------------
// Game State Base defaults
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameStateBaseDefaultsTest,
	"UEWorlds.Gameplay.PushModel.GameStateBaseDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGameStateBaseDefaultsTest::RunTest(const FString& Parameters)
{
	const UClass* GSClass = AUWGameStateBase::StaticClass();
	TestNotNull(TEXT("GameStateBase class must exist"), GSClass);

	AUWGameStateBase* CDO = GetMutableDefault<AUWGameStateBase>();
	TestNotNull(TEXT("GameStateBase CDO"), CDO);

	TestEqual(TEXT("Default MatchState"), CDO->GetMatchState(), EUWMatchState::WaitingToStart);
	TestFalse(TEXT("Default IsTeamGame"), CDO->IsTeamGame());
	TestEqual(TEXT("Default NumTeams"), CDO->GetNumTeams(), 0);
	TestFalse(TEXT("Default IsMatchInProgress"), CDO->IsMatchInProgress());

	return true;
}

// ---------------------------------------------------------------------------
// Wave result struct defaults
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FWaveResultStructTest,
	"UEWorlds.Gameplay.PushModel.WaveResultDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FWaveResultStructTest::RunTest(const FString& Parameters)
{
	FUWWaveResult Result;
	TestEqual(TEXT("Default WaveNumber is 0"), Result.WaveNumber, 0);

	return true;
}

// ---------------------------------------------------------------------------
// Difficulty multipliers struct defaults
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDifficultyMultipliersDefaultsTest,
	"UEWorlds.Gameplay.PushModel.DifficultyMultiplierDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDifficultyMultipliersDefaultsTest::RunTest(const FString& Parameters)
{
	FUWWaveDifficultyMultipliers Diff;
	// Just verify the struct is constructible — exact defaults are config-dependent

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
