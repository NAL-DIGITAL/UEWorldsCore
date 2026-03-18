// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWSurvivalTypes.generated.h"

/**
 * Single enemy spawn entry within a wave.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWEnemySpawnEntry
{
	GENERATED_BODY()

	/** Enemy pawn class to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	TSubclassOf<APawn> EnemyClass;

	/** Number of this enemy type to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "1"))
	int32 Count = 1;

	/** Budget cost for procedural wave generation. Higher cost = stronger enemy. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "1"))
	int32 SpawnCost = 10;

	/** Delay in seconds between spawning each unit of this entry */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float SpawnDelay = 0.5f;

	/** Tag identifying the enemy type (e.g. UW.Enemy.Ground, UW.Enemy.Air, UW.Enemy.Boss) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	FGameplayTag EnemyTypeTag;

	/** Minimum wave number before this entry can appear in procedural generation */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "1"))
	int32 MinWave = 1;

	/** Selection weight for procedural wave generation (higher = more likely to be picked) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.1"))
	float SelectionWeight = 1.0f;
};

/**
 * Difficulty multipliers applied to enemies on a per-wave basis.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWWaveDifficultyMultipliers
{
	GENERATED_BODY()

	/** Health multiplier (1.0 = base) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.1"))
	float HealthMultiplier = 1.0f;

	/** Damage multiplier (1.0 = base) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.1"))
	float DamageMultiplier = 1.0f;

	/** Speed multiplier (1.0 = base) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.1"))
	float SpeedMultiplier = 1.0f;

	/** Count multiplier — scales the number of enemies spawned (1.0 = base) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.1"))
	float CountMultiplier = 1.0f;
};

/**
 * Definition of a single wave.
 * Can be used both for predefined waves (designer-authored) and procedural wave templates.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWWaveDefinition
{
	GENERATED_BODY()

	/** Predefined enemy spawn entries. If empty and WaveBudget > 0, wave is generated procedurally. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	TArray<FUWEnemySpawnEntry> Enemies;

	/** Budget for procedural wave generation. Ignored if Enemies array is populated. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0"))
	int32 WaveBudget = 0;

	/** Is this a boss wave? Boss waves use spawn points tagged for bosses. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	bool bBossWave = false;

	/** Rest duration (seconds) after this wave before the next wave starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival", meta = (ClampMin = "0.0"))
	float RestDuration = 10.0f;

	/** Optional display name for this wave (for UI) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	FText WaveDisplayName;

	/** Difficulty multipliers for this specific wave. Overrides calculated values if set. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	FUWWaveDifficultyMultipliers DifficultyOverride;

	/** Whether DifficultyOverride should be used instead of calculated scaling */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival")
	bool bUseDifficultyOverride = false;

	/** Is this wave predefined (has explicit enemies)? */
	bool IsPredefined() const { return Enemies.Num() > 0; }
};

/**
 * Result/history of a completed wave.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWWaveResult
{
	GENERATED_BODY()

	/** Wave number (1-based) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Survival")
	int32 WaveNumber = 0;

	/** Total enemies spawned this wave */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Survival")
	int32 TotalEnemiesSpawned = 0;

	/** Time in seconds to clear the wave */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Survival")
	float ClearTime = 0.0f;

	/** Number of player deaths during this wave */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Survival")
	int32 PlayerDeaths = 0;

	/** Was this a boss wave? */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Survival")
	bool bWasBossWave = false;

	/** Total score earned during this wave */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Survival")
	int32 ScoreEarned = 0;
};

/**
 * Survival wave state — replicated to clients for HUD display.
 */
UENUM(BlueprintType)
enum class EUWSurvivalWaveState : uint8
{
	/** No wave active, waiting to start or in rest period */
	Idle,
	/** Wave is active, enemies spawning or alive */
	Active,
	/** Wave cleared, in rest period before next wave */
	Rest,
	/** All waves completed (victory) */
	Complete,
	/** All players dead (defeat) */
	Defeat
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWWaveStartedDelegate, int32, WaveNumber, bool, bBossWave);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWWaveClearedDelegate, int32, WaveNumber, float, ClearTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWAllWavesCompleteDelegate, int32, TotalWaves);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSurvivalDefeatDelegate, int32, WaveReached, int32, TotalScore);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWEnemyCountChangedDelegate, int32, EnemiesAlive, int32, EnemiesTotal);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSurvivalWaveStateChangedDelegate, EUWSurvivalWaveState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWEnemyKilledDelegate, APawn*, Enemy, AController*, Killer);
