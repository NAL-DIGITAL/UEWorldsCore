// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "GameModes/UWScoreTypes.h"
#include "Network/UWNetworkAuthority.h"
#include "UWGameModeConfig.generated.h"

// ========== Mode-Specific Config Structs ==========

/** Common game mode settings shared by all modes */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWGameModeCommonConfig
{
	GENERATED_BODY()

	/** Number of teams (0 = FFA) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Common")
	int32 NumTeams = 0;

	/** Respawn delay in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Common")
	float RespawnDelay = 3.0f;

	/** Warmup time before match starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Common")
	float WarmupTime = 10.0f;

	/** Minimum players to start */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Common")
	int32 MinPlayersToStart = 2;

	/** Auto-start when minimum players reached? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Common")
	bool bAutoStartMatch = true;

	/** Match time limit (0 = no limit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Common")
	float MatchTimeLimit = 600.0f;

	/** Score limit to win (0 = no limit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Common")
	int32 ScoreLimit = 0;

	/** Score configuration */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Common")
	FUWScoreConfig ScoreConfig;
};

/** Deathmatch-specific configuration */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWDeathmatchModeConfig
{
	GENERATED_BODY()

	/** Kill limit (0 = no limit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deathmatch")
	int32 KillLimit = 25;

	/** Enable multi-kill announcements? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deathmatch")
	bool bEnableMultiKills = true;

	/** Time window for multi-kill */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Deathmatch")
	float MultiKillWindow = 4.0f;
};

/** Race-specific configuration */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWRaceModeConfig
{
	GENERATED_BODY()

	/** Number of laps */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Race", meta = (ClampMin = "1"))
	int32 TotalLaps = 3;

	/** Countdown ticks before GO (e.g. 3 = "3, 2, 1, GO!") */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Race", meta = (ClampMin = "1"))
	int32 CountdownCount = 3;

	/** Seconds per countdown tick */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Race", meta = (ClampMin = "0.5"))
	float CountdownInterval = 1.0f;

	/** Points per checkpoint reached */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Race")
	int32 CheckpointPoints = 50;

	/** Points per lap completed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Race")
	int32 LapPoints = 200;

	/** Base points for finishing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Race")
	int32 FinishBasePoints = 1000;

	/** Points reduction per position */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Race")
	int32 FinishPointsReductionPerPlace = 200;
};

/** CTF-specific configuration */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWCTFModeConfig
{
	GENERATED_BODY()

	/** Number of flag captures to win */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CTF")
	int32 CaptureLimit = 3;

	/** Auto-return dropped flag after this many seconds (0 = no auto-return) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CTF")
	float FlagAutoReturnTime = 30.0f;

	/** Must own flag be home to capture? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CTF")
	bool bRequireOwnFlagHome = true;
};

/** King of the Hill configuration */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWKotHModeConfig
{
	GENERATED_BODY()

	/** Score needed to win */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KotH")
	int32 ScoreLimitToWin = 250;

	/** Points earned per second of hill control */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KotH")
	float PointsPerSecond = 1.0f;

	/** How fast the hill is captured (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KotH")
	float CaptureSpeed = 5.0f;

	/** Contested hill awards no points? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "KotH")
	bool bContestedStopsScoring = true;
};

/** Elimination configuration */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWEliminationModeConfig
{
	GENERATED_BODY()

	/** Rounds needed to win */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Elimination")
	int32 RoundsToWin = 5;

	/** Lives per player per round */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Elimination")
	int32 LivesPerRound = 1;

	/** Round time limit (0 = no limit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Elimination")
	float RoundTimeLimit = 120.0f;
};

/** Battle Royale configuration */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWBattleRoyaleModeConfig
{
	GENERATED_BODY()

	/** Seconds between zone shrinks */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BattleRoyale")
	float ShrinkInterval = 120.0f;

	/** Damage per second outside safe zone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BattleRoyale")
	float DamageOutsideZone = 5.0f;

	/** Solo mode (false = squads) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BattleRoyale")
	bool bSoloMode = true;

	/** Squad size (if not solo) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "BattleRoyale")
	int32 SquadSize = 4;
};

/** Survival (PvE) configuration */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWSurvivalModeConfig
{
	GENERATED_BODY()

	/** Total waves (0 = endless) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	int32 TotalWaveCount = 0;

	/** Seconds between waves */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	float WaveDelay = 15.0f;

	/** Health scale per wave (1.05 = +5% per wave) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	float HealthScalePerWave = 1.05f;

	/** Damage scale per wave */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Survival")
	float DamageScalePerWave = 1.03f;
};

/** Tower Defense configuration */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWTowerDefenseModeConfig
{
	GENERATED_BODY()

	/** Starting gold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TowerDefense")
	int32 StartingGold = 500;

	/** Starting lives */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TowerDefense")
	int32 StartingLives = 20;

	/** Gold earned per kill */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TowerDefense")
	int32 GoldPerKill = 10;

	/** Gold earned per wave clear */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "TowerDefense")
	int32 GoldPerWaveClear = 50;
};

/** Horror configuration */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWHorrorModeConfig
{
	GENERATED_BODY()

	/** Maximum survival time in seconds (0 = no limit) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horror")
	float MaxSurvivalTime = 600.0f;

	/** Players must find exit to win */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horror")
	bool bEscapeObjective = true;

	/** Base sanity drain per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horror")
	float SanityDrainRate = 0.5f;

	/** Sanity drain multiplier when in darkness */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horror")
	float DarknessMultiplier = 2.0f;

	/** Seconds between threat spawns */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horror")
	float ThreatSpawnInterval = 30.0f;

	/** Maximum simultaneous threats */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horror")
	int32 MaxActiveThreats = 3;

	/** Dead players become spectators (no respawn) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horror")
	bool bPermaDeath = true;

	/** Jumpscare probability per proximity check (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horror", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float JumpscareChance = 0.3f;

	/** Sanity recovery rate in safe zones per second */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Horror")
	float SafeZoneRecoveryRate = 5.0f;
};

// ========== Network Preset ==========

/** Network optimization preset for different game modes */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWNetworkPreset
{
	GENERATED_BODY()

	/** Server tick rate override (0 = engine default) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	int32 ServerTickRate = 0;

	/** Net update frequency for player pawns */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	float PawnNetUpdateFrequency = 100.0f;

	/** Net update frequency for game state */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	float GameStateNetUpdateFrequency = 10.0f;

	/** Maximum move delta time for movement (anti-lag) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	float MaxMoveDeltaTime = 0.125f;

	/** Use relevancy culling? Reduces bandwidth for large player counts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	bool bUseRelevancyCulling = true;

	/** Net relevancy distance (0 = always relevant) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Network")
	float NetRelevancyDistance = 0.0f;
};

// ========== Main Config Data Asset ==========

/**
 * UUWGameModeConfig — Data-driven game mode configuration.
 *
 * Replaces hardcoded EditDefaultsOnly properties on game mode classes.
 * Assign to a game mode's ModeConfig property to override defaults.
 * The AI editor can create these as data assets without Blueprint subclassing.
 *
 * Usage:
 *   1. Create a UUWGameModeConfig asset in the editor
 *   2. Set the GameModeTag to identify which mode (UW.Mode.Deathmatch, etc.)
 *   3. Configure Common + the relevant mode-specific struct
 *   4. Assign to the game mode's ModeConfig property
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API UUWGameModeConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Which game mode this config is for */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Config")
	FGameplayTag GameModeTag;

	/** Display name for UI/editor */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Config")
	FText DisplayName;

	/** Description of this configuration */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Config")
	FText Description;

	// ========== Common ==========

	/** Settings shared by all game modes */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Common")
	FUWGameModeCommonConfig Common;

	/** Network optimization preset */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Network")
	FUWNetworkPreset NetworkPreset;

	/** Network topology — Dedicated (server authority) or Shared (distributed authority) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Network")
	EUWNetworkTopology NetworkTopology = EUWNetworkTopology::Dedicated;

	// ========== Mode-Specific ==========

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deathmatch", meta = (EditConditionHides))
	FUWDeathmatchModeConfig Deathmatch;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Race", meta = (EditConditionHides))
	FUWRaceModeConfig Race;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CTF", meta = (EditConditionHides))
	FUWCTFModeConfig CTF;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KotH", meta = (EditConditionHides))
	FUWKotHModeConfig KotH;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Elimination", meta = (EditConditionHides))
	FUWEliminationModeConfig Elimination;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "BattleRoyale", meta = (EditConditionHides))
	FUWBattleRoyaleModeConfig BattleRoyale;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Survival", meta = (EditConditionHides))
	FUWSurvivalModeConfig Survival;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TowerDefense", meta = (EditConditionHides))
	FUWTowerDefenseModeConfig TowerDefense;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Horror", meta = (EditConditionHides))
	FUWHorrorModeConfig Horror;

	// ========== Data Asset Interface ==========

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("UWGameModeConfig"), GetFName());
	}
};

// ========== Predefined Network Presets ==========

namespace UWNetworkPresets
{
	/** High-precision preset for competitive modes (Deathmatch, Elimination) */
	inline FUWNetworkPreset Competitive()
	{
		FUWNetworkPreset P;
		P.ServerTickRate = 60;
		P.PawnNetUpdateFrequency = 100.0f;
		P.GameStateNetUpdateFrequency = 10.0f;
		P.MaxMoveDeltaTime = 0.125f;
		P.bUseRelevancyCulling = false;
		P.NetRelevancyDistance = 0.0f;
		return P;
	}

	/** Race preset: high pawn update, relaxed game state */
	inline FUWNetworkPreset Racing()
	{
		FUWNetworkPreset P;
		P.ServerTickRate = 30;
		P.PawnNetUpdateFrequency = 60.0f;
		P.GameStateNetUpdateFrequency = 5.0f;
		P.MaxMoveDeltaTime = 0.25f;
		P.bUseRelevancyCulling = true;
		P.NetRelevancyDistance = 50000.0f; // 500m for large tracks
		return P;
	}

	/** Large-scale preset for Battle Royale / high player counts */
	inline FUWNetworkPreset LargeScale()
	{
		FUWNetworkPreset P;
		P.ServerTickRate = 30;
		P.PawnNetUpdateFrequency = 30.0f;
		P.GameStateNetUpdateFrequency = 5.0f;
		P.MaxMoveDeltaTime = 0.25f;
		P.bUseRelevancyCulling = true;
		P.NetRelevancyDistance = 15000.0f; // 150m
		return P;
	}

	/** PvE preset for Survival/Tower Defense */
	inline FUWNetworkPreset PvE()
	{
		FUWNetworkPreset P;
		P.ServerTickRate = 30;
		P.PawnNetUpdateFrequency = 50.0f;
		P.GameStateNetUpdateFrequency = 5.0f;
		P.MaxMoveDeltaTime = 0.25f;
		P.bUseRelevancyCulling = true;
		P.NetRelevancyDistance = 20000.0f;
		return P;
	}

	/** Horror preset: moderate tick, relevancy culling for atmosphere-heavy scenes */
	inline FUWNetworkPreset Horror()
	{
		FUWNetworkPreset P;
		P.ServerTickRate = 30;
		P.PawnNetUpdateFrequency = 50.0f;
		P.GameStateNetUpdateFrequency = 10.0f;
		P.MaxMoveDeltaTime = 0.25f;
		P.bUseRelevancyCulling = true;
		P.NetRelevancyDistance = 15000.0f;
		return P;
	}
}
