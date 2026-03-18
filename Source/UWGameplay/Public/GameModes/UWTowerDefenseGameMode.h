// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "UWTowerDefenseGameMode.generated.h"

class AUWTDLane;
class AUWTowerBase;

/**
 * Configuration for a single spawn group within a TD wave.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWTDWaveConfig
{
	GENERATED_BODY()

	/** Enemy pawn class to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TowerDefense")
	TSubclassOf<APawn> EnemyClass;

	/** Number of enemies to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TowerDefense", meta = (ClampMin = "1"))
	int32 Count = 5;

	/** Interval between individual spawns in this group (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TowerDefense", meta = (ClampMin = "0.1"))
	float SpawnInterval = 1.0f;

	/** Lane index this group spawns on (must match an AUWTDLane::LaneIndex) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TowerDefense", meta = (ClampMin = "0"))
	int32 LaneIndex = 0;

	/** Movement speed multiplier for this group (applied on top of lane default speed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|TowerDefense", meta = (ClampMin = "0.1"))
	float SpeedMultiplier = 1.0f;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTDWaveStartedDelegate, int32, WaveNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTDWaveClearedDelegate, int32, WaveNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTDLivesChangedDelegate, int32, CurrentLives);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWTDGoldChangedDelegate, int32, CurrentGold);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWTDDefeatDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWTDVictoryDelegate);

/**
 * AUWTowerDefenseGameMode - Tower Defense game mode.
 *
 * Manages:
 * - Wave-based enemy spawning along spline lanes
 * - Tower placement / upgrade / sell economy
 * - Lives system (enemies reaching the end cost lives)
 * - Gold economy (earn from kills and wave completion)
 * - Victory (all waves cleared) and defeat (lives <= 0) conditions
 *
 * Authority-only: All spawning, economy, and wave logic runs on the server.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API AUWTowerDefenseGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWTowerDefenseGameMode();

	// ========== Lane Configuration ==========

	/** Lanes in the level. Populated from level actors if empty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TowerDefense|Lanes")
	TArray<TObjectPtr<AUWTDLane>> Lanes;

	// ========== Economy ==========

	/** Starting gold for the player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TowerDefense|Economy", meta = (ClampMin = "0"))
	int32 StartingGold = 500;

	/** Starting lives */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TowerDefense|Economy", meta = (ClampMin = "1"))
	int32 StartingLives = 20;

	/** Gold earned per enemy kill */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TowerDefense|Economy", meta = (ClampMin = "0"))
	int32 GoldPerKill = 15;

	/** Bonus gold earned for clearing a wave */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TowerDefense|Economy", meta = (ClampMin = "0"))
	int32 GoldPerWave = 50;

	// ========== Wave Configuration ==========

	/** Seconds between waves (intermission/setup time) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TowerDefense|Waves", meta = (ClampMin = "1.0"))
	float WaveInterval = 15.0f;

	/** Total waves (0 = endless) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TowerDefense|Waves", meta = (ClampMin = "0"))
	int32 TotalWaves = 20;

	/** Predefined wave configurations. If fewer than TotalWaves, remaining waves auto-scale. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|TowerDefense|Waves")
	TArray<FUWTDWaveConfig> WaveConfigs;

	// ========== Replicated State ==========

	/** Current wave number (0 = not started, 1-based during play) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|TowerDefense|State")
	int32 CurrentWave = 0;

	/** Current lives remaining */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentLives, BlueprintReadOnly, Category = "UW|TowerDefense|State")
	int32 CurrentLives;

	/** Current gold */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentGold, BlueprintReadOnly, Category = "UW|TowerDefense|State")
	int32 CurrentGold;

	/** Number of enemies currently alive across all lanes */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|TowerDefense|State")
	int32 EnemiesAlive = 0;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|TowerDefense|Events")
	FUWTDWaveStartedDelegate OnWaveStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|TowerDefense|Events")
	FUWTDWaveClearedDelegate OnWaveCleared;

	UPROPERTY(BlueprintAssignable, Category = "UW|TowerDefense|Events")
	FUWTDLivesChangedDelegate OnLivesChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|TowerDefense|Events")
	FUWTDGoldChangedDelegate OnGoldChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|TowerDefense|Events")
	FUWTDDefeatDelegate OnDefeat;

	UPROPERTY(BlueprintAssignable, Category = "UW|TowerDefense|Events")
	FUWTDVictoryDelegate OnVictory;

	// ========== Wave Control ==========

	/** Start the next wave (can be called manually or auto-triggered) */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|TowerDefense")
	void StartNextWave();

	// ========== Enemy Events (call from enemy logic) ==========

	/** Report an enemy killed — awards gold, checks wave clear */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|TowerDefense")
	void OnEnemyKilled(AActor* Enemy);

	/** Report an enemy that reached the end of a lane — subtract lives, destroy enemy */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|TowerDefense")
	void OnEnemyReachedEnd(AActor* Enemy);

	// ========== Tower Management ==========

	/** Check if the player can afford to place a tower of the given class at a location */
	UFUNCTION(BlueprintPure, Category = "UW|TowerDefense")
	bool CanPlaceTower(TSubclassOf<AUWTowerBase> InTowerClass, const FVector& InLocation) const;

	/** Place a tower, deducting gold. Returns the placed tower or null on failure. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|TowerDefense")
	AUWTowerBase* PlaceTower(TSubclassOf<AUWTowerBase> InTowerClass, const FVector& InLocation);

	/** Check if a tower can be upgraded */
	UFUNCTION(BlueprintPure, Category = "UW|TowerDefense")
	bool CanUpgradeTower(AUWTowerBase* InTower) const;

	/** Sell a tower, refunding gold and destroying it */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|TowerDefense")
	void SellTower(AUWTowerBase* InTower);

protected:
	virtual void BeginPlay() override;
	virtual void StartMatch() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event: wave started */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|TowerDefense|Events", meta = (DisplayName = "On TD Wave Started"))
	void K2_OnTDWaveStarted(int32 WaveNumber);

	/** Blueprint event: wave cleared */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|TowerDefense|Events", meta = (DisplayName = "On TD Wave Cleared"))
	void K2_OnTDWaveCleared(int32 WaveNumber);

	/** Blueprint event: defeat */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|TowerDefense|Events", meta = (DisplayName = "On TD Defeat"))
	void K2_OnTDDefeat();

	/** Blueprint event: victory */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|TowerDefense|Events", meta = (DisplayName = "On TD Victory"))
	void K2_OnTDVictory();

private:
	// ========== Timers ==========

	/** Timer for intermission between waves */
	FTimerHandle WaveIntervalTimerHandle;

	/** Timer for staggered enemy spawning within a wave */
	FTimerHandle SpawnTimerHandle;

	// ========== Spawn State ==========

	/** Pending spawn configs for the current wave */
	TArray<FUWTDWaveConfig> PendingSpawnConfigs;

	/** Index into PendingSpawnConfigs */
	int32 PendingConfigIndex = 0;

	/** Remaining count for the current PendingSpawnConfigs entry */
	int32 PendingSpawnRemaining = 0;

	/** Total enemies spawned in the current wave */
	int32 WaveEnemiesSpawned = 0;

	/** Total enemies killed in the current wave */
	int32 WaveEnemiesKilled = 0;

	/** Whether all enemies have been spawned for the current wave */
	bool bAllEnemiesSpawned = false;

	/** All placed towers */
	UPROPERTY()
	TArray<TWeakObjectPtr<AUWTowerBase>> PlacedTowers;

	// ========== Internal Methods ==========

	/** Collect AUWTDLane actors from the level if Lanes is empty */
	void CollectLanes();

	/** Find a lane by index */
	AUWTDLane* FindLaneByIndex(int32 InLaneIndex) const;

	/** Build spawn config list for a given wave number */
	TArray<FUWTDWaveConfig> GetWaveSpawnConfigs(int32 WaveNumber) const;

	/** Generate a procedural wave config when predefined ones run out */
	TArray<FUWTDWaveConfig> GenerateProceduralWaveConfigs(int32 WaveNumber) const;

	/** Start spawning enemies for the current wave */
	void BeginWaveSpawning();

	/** Spawn the next enemy in the queue */
	void SpawnNextEnemy();

	/** Actually spawn an enemy pawn on a lane */
	APawn* SpawnEnemyOnLane(const FUWTDWaveConfig& Config, AUWTDLane* Lane);

	/** Check if the wave is cleared (all spawned and all killed) */
	void CheckWaveComplete();

	/** Check defeat condition (lives <= 0) */
	void CheckDefeat();

	/** Check victory condition (all waves cleared, no enemies remaining) */
	void CheckVictory();

	/** Handle defeat */
	void HandleDefeat();

	/** Handle victory */
	void HandleVictory();

	/** Set gold and broadcast event */
	void SetGold(int32 NewGold);

	/** Set lives and broadcast event */
	void SetLives(int32 NewLives);

	/** Rep notifies */
	UFUNCTION()
	void OnRep_CurrentLives();

	UFUNCTION()
	void OnRep_CurrentGold();
};
