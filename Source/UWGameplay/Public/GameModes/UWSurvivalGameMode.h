// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "GameModes/UWSurvivalTypes.h"
#include "UWSurvivalGameMode.generated.h"

class AUWSurvivalGameState;
class AUWSurvivalSpawnPoint;

/**
 * Wave generation mode.
 */
UENUM(BlueprintType)
enum class EUWWaveGenerationMode : uint8
{
	/** Use predefined wave definitions from the WaveDefinitions array */
	Predefined,
	/** Generate waves procedurally using the EnemyPool and budget scaling */
	Procedural,
	/** Use predefined waves when available, fall back to procedural for remaining */
	Mixed
};

/**
 * UWSurvivalGameMode - Wave-based PvE/survival game mode.
 *
 * Features:
 * - Wave-based enemy spawning with escalating difficulty
 * - Configurable wave count (0 = endless)
 * - Rest periods between waves
 * - Spawn budget system for procedural wave generation
 * - Boss waves every N waves
 * - Difficulty scaling per wave (health, damage, speed, count multipliers)
 * - Cooperative scoring (all players share team score)
 *
 * Authority-only: All spawning and wave logic runs on the server.
 * Clients receive state via AUWSurvivalGameState replication.
 */
UCLASS()
class UWGAMEPLAY_API AUWSurvivalGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWSurvivalGameMode();

	// ========== Wave Configuration ==========

	/** Total waves to play (0 = endless) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Waves", meta = (ClampMin = "0"))
	int32 TotalWaveCount = 0;

	/** Wave generation mode */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Waves")
	EUWWaveGenerationMode WaveGenerationMode = EUWWaveGenerationMode::Mixed;

	/** Predefined wave definitions. Used in Predefined and Mixed modes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Waves")
	TArray<FUWWaveDefinition> WaveDefinitions;

	/** Enemy pool for procedural wave generation. Each entry represents an available enemy type. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Waves")
	TArray<FUWEnemySpawnEntry> EnemyPool;

	/** Default rest duration between waves (overridden by per-wave settings) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Waves", meta = (ClampMin = "0.0"))
	float DefaultRestDuration = 15.0f;

	/** Whether to auto-start the first wave when the match begins */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Waves")
	bool bAutoStartFirstWave = true;

	/** Delay after match start before the first wave (seconds) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Waves", meta = (ClampMin = "0.0"))
	float FirstWaveDelay = 5.0f;

	// ========== Difficulty Scaling ==========

	/** Base budget for wave 1 in procedural mode */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Difficulty", meta = (ClampMin = "10"))
	int32 BaseBudget = 100;

	/** Budget increase per wave (additive) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Difficulty", meta = (ClampMin = "0"))
	int32 BudgetPerWave = 25;

	/** Budget multiplier per wave (multiplicative, applied after additive) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Difficulty", meta = (ClampMin = "1.0"))
	float BudgetMultiplierPerWave = 1.05f;

	/** Health scaling per wave (multiplied cumulatively) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Difficulty", meta = (ClampMin = "1.0"))
	float HealthScalePerWave = 1.05f;

	/** Damage scaling per wave */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Difficulty", meta = (ClampMin = "1.0"))
	float DamageScalePerWave = 1.03f;

	/** Speed scaling per wave */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Difficulty", meta = (ClampMin = "1.0"))
	float SpeedScalePerWave = 1.01f;

	/** Count scaling per wave (more enemies per wave) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Difficulty", meta = (ClampMin = "1.0"))
	float CountScalePerWave = 1.02f;

	/** Max difficulty multiplier cap (prevents infinite scaling) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Difficulty", meta = (ClampMin = "1.0"))
	float MaxDifficultyMultiplier = 10.0f;

	/** Additional budget per player beyond the first */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Difficulty", meta = (ClampMin = "0"))
	int32 BudgetPerExtraPlayer = 30;

	// ========== Boss Waves ==========

	/** Boss wave frequency — boss wave every N waves (0 = no boss waves) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Boss", meta = (ClampMin = "0"))
	int32 BossWaveFrequency = 5;

	/** Boss wave budget multiplier (applied on top of normal budget) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Boss", meta = (ClampMin = "1.0"))
	float BossBudgetMultiplier = 2.0f;

	/** Boss wave rest duration (typically longer to recover) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Boss", meta = (ClampMin = "0.0"))
	float BossRestDuration = 20.0f;

	// ========== Scoring ==========

	/** Points per enemy kill */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Scoring")
	int32 PointsPerKill = 100;

	/** Bonus points for clearing a wave */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Scoring")
	int32 WaveClearBonus = 500;

	/** Bonus multiplier per wave for wave clear bonus (wave 5 bonus = WaveClearBonus * 5 * WaveClearBonusScale) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Scoring", meta = (ClampMin = "0.0"))
	float WaveClearBonusScale = 0.5f;

	/** Bonus for no player deaths during a wave */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Scoring")
	int32 FlawlessWaveBonus = 250;

	/** Points per boss kill */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Scoring")
	int32 PointsPerBossKill = 500;

	// ========== Spawning ==========

	/** Maximum enemies alive at once (0 = no limit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Spawning", meta = (ClampMin = "0"))
	int32 MaxConcurrentEnemies = 30;

	/** Delay between individual enemy spawns within a wave (seconds) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Survival|Spawning", meta = (ClampMin = "0.0"))
	float SpawnInterval = 0.5f;

	/** Minimum players required (1 for PvE) */
	// Override from base: survival needs only 1 player

	// ========== Events ==========

	/** Called when a wave starts */
	UPROPERTY(BlueprintAssignable, Category = "UW|Survival|Events")
	FUWWaveStartedDelegate OnWaveStarted;

	/** Called when a wave is cleared */
	UPROPERTY(BlueprintAssignable, Category = "UW|Survival|Events")
	FUWWaveClearedDelegate OnWaveCleared;

	/** Called when all waves are complete (victory) */
	UPROPERTY(BlueprintAssignable, Category = "UW|Survival|Events")
	FUWAllWavesCompleteDelegate OnAllWavesComplete;

	/** Called when all players are dead (defeat) */
	UPROPERTY(BlueprintAssignable, Category = "UW|Survival|Events")
	FUWSurvivalDefeatDelegate OnSurvivalDefeat;

	/** Called when an enemy is killed */
	UPROPERTY(BlueprintAssignable, Category = "UW|Survival|Events")
	FUWEnemyKilledDelegate OnEnemyKilled;

	// ========== Manual Control ==========

	/** Manually start the next wave (for non-auto modes or skip rest) */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Survival")
	void StartNextWave();

	/** Skip the current rest period and start the next wave immediately */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Survival")
	void SkipRestPeriod();

	/** Report an enemy killed (call from enemy death logic) */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|Survival")
	void ReportEnemyKilled(APawn* Enemy, AController* Killer, AUWSurvivalSpawnPoint* SpawnPoint);

	/** Get current wave number */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	int32 GetCurrentWave() const { return CurrentWaveNumber; }

	/** Is the given wave number a boss wave? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	bool IsBossWaveNumber(int32 WaveNumber) const;

	/** Get calculated difficulty for a wave number */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	FUWWaveDifficultyMultipliers GetDifficultyForWave(int32 WaveNumber) const;

	/** Get calculated budget for a wave number */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	int32 GetBudgetForWave(int32 WaveNumber) const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void InitGameState() override;
	virtual void StartMatch() override;
	virtual void OnPlayerDeath(AController* Player, AActor* Killer) override;
	virtual void OnGameEvent(const FUWScoreEventData& Event) override;

	/** Blueprint event: wave started */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Survival|Events", meta = (DisplayName = "On Wave Started"))
	void K2_OnWaveStarted(int32 WaveNumber, bool bBossWave);

	/** Blueprint event: wave cleared */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Survival|Events", meta = (DisplayName = "On Wave Cleared"))
	void K2_OnWaveCleared(int32 WaveNumber, float ClearTime);

	/** Blueprint event: all waves complete */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Survival|Events", meta = (DisplayName = "On All Waves Complete"))
	void K2_OnAllWavesComplete(int32 TotalWaves);

	/** Blueprint event: defeat */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Survival|Events", meta = (DisplayName = "On Survival Defeat"))
	void K2_OnSurvivalDefeat(int32 WaveReached);

	/** Blueprint event: enemy killed (for custom FX/logic) */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|Survival|Events", meta = (DisplayName = "On Enemy Killed"))
	void K2_OnEnemyKilled(APawn* Enemy, AController* Killer);

	/** Get the survival game state */
	AUWSurvivalGameState* GetSurvivalGameState() const;

private:
	// ========== Wave State ==========

	/** Current wave number (1-based, 0 = not started) */
	int32 CurrentWaveNumber = 0;

	/** Enemies remaining to spawn this wave */
	TArray<FUWEnemySpawnEntry> PendingSpawns;

	/** Index into PendingSpawns for staggered spawning */
	int32 PendingSpawnIndex = 0;

	/** Count remaining for current PendingSpawns entry */
	int32 PendingSpawnRemaining = 0;

	/** Number of enemies spawned in the current wave */
	int32 WaveEnemiesSpawned = 0;

	/** Number of enemies killed in the current wave */
	int32 WaveEnemiesKilled = 0;

	/** Player deaths during current wave (for flawless tracking) */
	int32 WavePlayerDeaths = 0;

	/** Wave start time (for clear time calculation) */
	float WaveStartServerTime = 0.0f;

	/** Whether all enemies for the current wave have been spawned */
	bool bAllEnemiesSpawned = false;

	// ========== Timers ==========

	/** Timer for first wave delay */
	FTimerHandle FirstWaveTimerHandle;

	/** Timer for rest period between waves */
	FTimerHandle RestTimerHandle;

	/** Timer for staggered enemy spawning */
	FTimerHandle SpawnTimerHandle;

	// ========== Cached References ==========

	/** Cached spawn points found in the level */
	UPROPERTY()
	TArray<TObjectPtr<AUWSurvivalSpawnPoint>> CachedSpawnPoints;

	// ========== Internal Methods ==========

	/** Collect all AUWSurvivalSpawnPoint actors in the level */
	void CollectSpawnPoints();

	/** Begin a wave (set up state and start spawning) */
	void BeginWave(int32 WaveNumber);

	/** Get or generate the wave definition for a wave number */
	FUWWaveDefinition GetWaveDefinition(int32 WaveNumber) const;

	/** Generate a procedural wave definition based on budget */
	FUWWaveDefinition GenerateProceduralWave(int32 WaveNumber) const;

	/** Flatten a wave definition into a sequence of spawn entries (applies count multiplier) */
	TArray<FUWEnemySpawnEntry> FlattenWaveForSpawning(const FUWWaveDefinition& Wave, int32 WaveNumber) const;

	/** Spawn the next batch of enemies (called by SpawnTimerHandle) */
	void SpawnNextEnemy();

	/** Pick a suitable spawn point for an enemy type */
	AUWSurvivalSpawnPoint* PickSpawnPoint(const FGameplayTag& EnemyTypeTag, bool bBoss) const;

	/** Actually spawn an enemy pawn at a location */
	APawn* SpawnEnemyAtPoint(const FUWEnemySpawnEntry& Entry, AUWSurvivalSpawnPoint* SpawnPoint);

	/** Called when all enemies for a wave have been killed */
	void HandleWaveCleared();

	/** Start rest period before next wave */
	void BeginRestPeriod(float Duration);

	/** Called when rest period ends */
	void OnRestPeriodComplete();

	/** Check if all players are dead (defeat condition) */
	bool AreAllPlayersDead() const;

	/** Handle survival defeat */
	void HandleDefeat();

	/** Handle victory (all waves cleared) */
	void HandleVictory();

	/** Get number of connected players */
	int32 GetPlayerCount() const;

	/** Calculate wave score bonus */
	int32 CalculateWaveClearBonus(int32 WaveNumber, bool bFlawless) const;
};
