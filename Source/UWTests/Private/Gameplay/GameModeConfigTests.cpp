// Copyright NALWorlds Team. All Rights Reserved.

#if WITH_DEV_AUTOMATION_TESTS

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "GameModes/UWGameModeConfig.h"
#include "GameModes/UWGameModeBase.h"
#include "Tags/UWGameModeTags.h"

// ---------------------------------------------------------------------------
// UUWGameModeConfig CDO
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameModeConfigCDOTest,
	"UEWorlds.Gameplay.GameModeConfig.CDOValid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGameModeConfigCDOTest::RunTest(const FString& Parameters)
{
	const UClass* ConfigClass = UUWGameModeConfig::StaticClass();
	TestNotNull(TEXT("UUWGameModeConfig StaticClass must exist"), ConfigClass);
	TestTrue(TEXT("UUWGameModeConfig must derive from UPrimaryDataAsset"),
		ConfigClass->IsChildOf(UPrimaryDataAsset::StaticClass()));

	return true;
}

// ---------------------------------------------------------------------------
// Common Config Defaults
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameModeCommonConfigDefaultsTest,
	"UEWorlds.Gameplay.GameModeConfig.CommonDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGameModeCommonConfigDefaultsTest::RunTest(const FString& Parameters)
{
	FUWGameModeCommonConfig Common;
	TestEqual(TEXT("Default NumTeams must be 0"), Common.NumTeams, 0);
	TestEqual(TEXT("Default RespawnDelay must be 3"), Common.RespawnDelay, 3.0f);
	TestEqual(TEXT("Default WarmupTime must be 10"), Common.WarmupTime, 10.0f);
	TestEqual(TEXT("Default MinPlayersToStart must be 2"), Common.MinPlayersToStart, 2);
	TestTrue(TEXT("Default bAutoStartMatch must be true"), Common.bAutoStartMatch);
	TestEqual(TEXT("Default MatchTimeLimit must be 600"), Common.MatchTimeLimit, 600.0f);
	TestEqual(TEXT("Default ScoreLimit must be 0"), Common.ScoreLimit, 0);

	return true;
}

// ---------------------------------------------------------------------------
// Mode-Specific Config Defaults
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FDeathmatchConfigDefaultsTest,
	"UEWorlds.Gameplay.GameModeConfig.DeathmatchDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FDeathmatchConfigDefaultsTest::RunTest(const FString& Parameters)
{
	FUWDeathmatchModeConfig DM;
	TestEqual(TEXT("Default KillLimit must be 25"), DM.KillLimit, 25);
	TestTrue(TEXT("Default bEnableMultiKills must be true"), DM.bEnableMultiKills);
	TestEqual(TEXT("Default MultiKillWindow must be 4"), DM.MultiKillWindow, 4.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FRaceConfigDefaultsTest,
	"UEWorlds.Gameplay.GameModeConfig.RaceDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FRaceConfigDefaultsTest::RunTest(const FString& Parameters)
{
	FUWRaceModeConfig Race;
	TestEqual(TEXT("Default TotalLaps must be 3"), Race.TotalLaps, 3);
	TestEqual(TEXT("Default CountdownCount must be 3"), Race.CountdownCount, 3);
	TestEqual(TEXT("Default CheckpointPoints must be 50"), Race.CheckpointPoints, 50);
	TestEqual(TEXT("Default LapPoints must be 200"), Race.LapPoints, 200);
	TestEqual(TEXT("Default FinishBasePoints must be 1000"), Race.FinishBasePoints, 1000);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FEliminationConfigDefaultsTest,
	"UEWorlds.Gameplay.GameModeConfig.EliminationDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FEliminationConfigDefaultsTest::RunTest(const FString& Parameters)
{
	FUWEliminationModeConfig Elim;
	TestEqual(TEXT("Default RoundsToWin must be 5"), Elim.RoundsToWin, 5);
	TestEqual(TEXT("Default LivesPerRound must be 1"), Elim.LivesPerRound, 1);
	TestEqual(TEXT("Default RoundTimeLimit must be 120"), Elim.RoundTimeLimit, 120.0f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FSurvivalConfigDefaultsTest,
	"UEWorlds.Gameplay.GameModeConfig.SurvivalDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FSurvivalConfigDefaultsTest::RunTest(const FString& Parameters)
{
	FUWSurvivalModeConfig Surv;
	TestEqual(TEXT("Default TotalWaveCount must be 0 (endless)"), Surv.TotalWaveCount, 0);
	TestEqual(TEXT("Default WaveDelay must be 15"), Surv.WaveDelay, 15.0f);
	TestEqual(TEXT("Default HealthScalePerWave must be 1.05"), Surv.HealthScalePerWave, 1.05f);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FTowerDefenseConfigDefaultsTest,
	"UEWorlds.Gameplay.GameModeConfig.TowerDefenseDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FTowerDefenseConfigDefaultsTest::RunTest(const FString& Parameters)
{
	FUWTowerDefenseModeConfig TD;
	TestEqual(TEXT("Default StartingGold must be 500"), TD.StartingGold, 500);
	TestEqual(TEXT("Default StartingLives must be 20"), TD.StartingLives, 20);
	TestEqual(TEXT("Default GoldPerKill must be 10"), TD.GoldPerKill, 10);
	TestEqual(TEXT("Default GoldPerWaveClear must be 50"), TD.GoldPerWaveClear, 50);

	return true;
}

// ---------------------------------------------------------------------------
// Network Presets
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNetworkPresetDefaultsTest,
	"UEWorlds.Gameplay.GameModeConfig.NetworkPresetDefaults",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNetworkPresetDefaultsTest::RunTest(const FString& Parameters)
{
	FUWNetworkPreset Default;
	TestEqual(TEXT("Default ServerTickRate must be 0 (engine default)"), Default.ServerTickRate, 0);
	TestEqual(TEXT("Default PawnNetUpdateFrequency must be 100"), Default.PawnNetUpdateFrequency, 100.0f);
	TestTrue(TEXT("Default bUseRelevancyCulling must be true"), Default.bUseRelevancyCulling);

	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FNetworkPresetFactoriesTest,
	"UEWorlds.Gameplay.GameModeConfig.NetworkPresetFactories",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FNetworkPresetFactoriesTest::RunTest(const FString& Parameters)
{
	// Competitive preset
	FUWNetworkPreset Comp = UWNetworkPresets::Competitive();
	TestEqual(TEXT("Competitive tick rate must be 60"), Comp.ServerTickRate, 60);
	TestFalse(TEXT("Competitive must not use relevancy culling"), Comp.bUseRelevancyCulling);

	// Racing preset
	FUWNetworkPreset Race = UWNetworkPresets::Racing();
	TestEqual(TEXT("Racing tick rate must be 30"), Race.ServerTickRate, 30);
	TestTrue(TEXT("Racing must use relevancy culling"), Race.bUseRelevancyCulling);
	TestTrue(TEXT("Racing relevancy distance must be large"), Race.NetRelevancyDistance > 10000.0f);

	// Large-scale preset
	FUWNetworkPreset Large = UWNetworkPresets::LargeScale();
	TestEqual(TEXT("LargeScale pawn update must be 30"), Large.PawnNetUpdateFrequency, 30.0f);

	// PvE preset
	FUWNetworkPreset PvE = UWNetworkPresets::PvE();
	TestEqual(TEXT("PvE tick rate must be 30"), PvE.ServerTickRate, 30);

	return true;
}

// ---------------------------------------------------------------------------
// Config Instantiation
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameModeConfigInstantiationTest,
	"UEWorlds.Gameplay.GameModeConfig.Instantiation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGameModeConfigInstantiationTest::RunTest(const FString& Parameters)
{
	UUWGameModeConfig* Config = NewObject<UUWGameModeConfig>();
	TestNotNull(TEXT("Config instance must be valid"), Config);

	// Set game mode tag and verify
	Config->GameModeTag = UWTags::Mode_Deathmatch;
	TestTrue(TEXT("GameModeTag must match deathmatch"),
		Config->GameModeTag == UWTags::Mode_Deathmatch);

	// Modify config and verify
	Config->Common.NumTeams = 2;
	Config->Common.MatchTimeLimit = 300.0f;
	Config->Deathmatch.KillLimit = 50;
	TestEqual(TEXT("Modified NumTeams must be 2"), Config->Common.NumTeams, 2);
	TestEqual(TEXT("Modified MatchTimeLimit must be 300"), Config->Common.MatchTimeLimit, 300.0f);
	TestEqual(TEXT("Modified KillLimit must be 50"), Config->Deathmatch.KillLimit, 50);

	// Verify primary asset ID
	FPrimaryAssetId AssetId = Config->GetPrimaryAssetId();
	TestTrue(TEXT("PrimaryAssetType must be UWGameModeConfig"),
		AssetId.PrimaryAssetType.GetName() == TEXT("UWGameModeConfig"));

	return true;
}

// ---------------------------------------------------------------------------
// Game Mode Base has ModeConfig property
// ---------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(
	FGameModeBaseModeConfigPropertyTest,
	"UEWorlds.Gameplay.GameModeConfig.BaseHasModeConfig",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FGameModeBaseModeConfigPropertyTest::RunTest(const FString& Parameters)
{
	const UClass* GameModeClass = AUWGameModeBase::StaticClass();
	const FProperty* ModeConfigProp = GameModeClass->FindPropertyByName(TEXT("ModeConfig"));
	TestNotNull(TEXT("ModeConfig property must exist on AUWGameModeBase"), ModeConfigProp);

	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
