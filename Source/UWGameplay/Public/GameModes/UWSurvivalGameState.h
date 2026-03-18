// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWSurvivalTypes.h"
#include "UWSurvivalGameState.generated.h"

/**
 * UWSurvivalGameState - Replicated game state for survival/PvE mode.
 * Tracks wave progression, enemy counts, and cooperative scoring.
 */
UCLASS()
class UWGAMEPLAY_API AUWSurvivalGameState : public AUWGameStateBase
{
	GENERATED_BODY()

public:
	AUWSurvivalGameState();

	// ========== Wave State Queries ==========

	/** Get current wave number (1-based, 0 = no wave started) */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	int32 GetCurrentWave() const { return CurrentWave; }

	/** Get total number of waves (0 = endless) */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	int32 GetTotalWaves() const { return TotalWaves; }

	/** Get current wave state */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	EUWSurvivalWaveState GetWaveState() const { return WaveState; }

	/** Get number of enemies currently alive */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	int32 GetEnemiesAlive() const { return EnemiesAlive; }

	/** Get total enemies spawned this wave */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	int32 GetEnemiesTotal() const { return EnemiesTotal; }

	/** Get total enemies killed across all waves */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	int32 GetTotalEnemiesKilled() const { return TotalEnemiesKilled; }

	/** Is current wave a boss wave? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	bool IsBossWave() const { return bCurrentWaveIsBoss; }

	/** Get elapsed time for the current wave */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	float GetCurrentWaveElapsedTime() const;

	/** Get remaining rest time between waves (0 if not resting) */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	float GetRestTimeRemaining() const;

	/** Is the survival mode in endless mode? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	bool IsEndless() const { return TotalWaves == 0; }

	/** Get team total score (cooperative — sum of all player scores) */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	int32 GetTeamTotalScore() const { return TeamTotalScore; }

	/** Get difficulty multipliers for the current wave */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	FUWWaveDifficultyMultipliers GetCurrentDifficulty() const { return CurrentDifficulty; }

	// ========== Wave History ==========

	/** Get results for all completed waves */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	const TArray<FUWWaveResult>& GetWaveHistory() const { return WaveHistory; }

	/** Get result for a specific wave (returns empty if not completed) */
	UFUNCTION(BlueprintPure, Category = "UW|Survival")
	FUWWaveResult GetWaveResult(int32 WaveNumber) const;

	// ========== Events ==========

	/** Called when wave state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Survival|Events")
	FUWSurvivalWaveStateChangedDelegate OnWaveStateChanged;

	/** Called when enemy count changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Survival|Events")
	FUWEnemyCountChangedDelegate OnEnemyCountChanged;

	// ========== Server-Only Modification ==========

	/** Set wave state (server only) */
	void SetWaveState(EUWSurvivalWaveState NewState);

	/** Set current wave info (server only) */
	void SetCurrentWaveInfo(int32 InWaveNumber, int32 InTotalWaves, bool bIsBoss);

	/** Set enemy counts (server only) */
	void SetEnemyCounts(int32 InAlive, int32 InTotal);

	/** Increment enemies killed counter */
	void IncrementEnemiesKilled();

	/** Record an enemy spawned (increments both alive and total) */
	void RecordEnemySpawned();

	/** Record an enemy killed (decrements alive) */
	void RecordEnemyKilled();

	/** Set current difficulty multipliers */
	void SetCurrentDifficulty(const FUWWaveDifficultyMultipliers& InDifficulty);

	/** Add team score (cooperative) */
	void AddTeamTotalScore(int32 Amount);

	/** Record wave start time */
	void RecordWaveStartTime();

	/** Record rest start time and duration */
	void RecordRestStart(float Duration);

	/** Add a completed wave result to history */
	void AddWaveResult(const FUWWaveResult& Result);

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_WaveState();

	UFUNCTION()
	void OnRep_EnemyCounts();

	UFUNCTION()
	void OnRep_CurrentWave();

	/** Override: survival mode has no time/score based auto-win from base */
	virtual void CheckWinConditions() override;

private:
	/** Current wave number (1-based) */
	UPROPERTY(ReplicatedUsing = OnRep_CurrentWave)
	int32 CurrentWave = 0;

	/** Total waves to play (0 = endless) */
	UPROPERTY(Replicated)
	int32 TotalWaves = 0;

	/** Current wave state */
	UPROPERTY(ReplicatedUsing = OnRep_WaveState)
	EUWSurvivalWaveState WaveState = EUWSurvivalWaveState::Idle;

	/** Enemies currently alive */
	UPROPERTY(ReplicatedUsing = OnRep_EnemyCounts)
	int32 EnemiesAlive = 0;

	/** Total enemies spawned this wave */
	UPROPERTY(ReplicatedUsing = OnRep_EnemyCounts)
	int32 EnemiesTotal = 0;

	/** Total enemies killed across all waves */
	UPROPERTY(Replicated)
	int32 TotalEnemiesKilled = 0;

	/** Is current wave a boss wave? */
	UPROPERTY(Replicated)
	bool bCurrentWaveIsBoss = false;

	/** Team total score (cooperative) */
	UPROPERTY(Replicated)
	int32 TeamTotalScore = 0;

	/** Current difficulty multipliers */
	UPROPERTY(Replicated)
	FUWWaveDifficultyMultipliers CurrentDifficulty;

	/** Server time when current wave started */
	UPROPERTY(Replicated)
	float WaveStartTime = 0.0f;

	/** Server time when rest period started */
	UPROPERTY(Replicated)
	float RestStartTime = 0.0f;

	/** Duration of current rest period */
	UPROPERTY(Replicated)
	float RestDuration = 0.0f;

	/** History of completed waves */
	UPROPERTY(Replicated)
	TArray<FUWWaveResult> WaveHistory;
};
