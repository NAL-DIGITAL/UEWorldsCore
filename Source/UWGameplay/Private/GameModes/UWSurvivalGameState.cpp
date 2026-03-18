// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWSurvivalGameState.h"
#include "Net/UnrealNetwork.h"

AUWSurvivalGameState::AUWSurvivalGameState()
{
	bReplicates = true;
}

void AUWSurvivalGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSurvivalGameState, CurrentWave);
	DOREPLIFETIME(AUWSurvivalGameState, TotalWaves);
	DOREPLIFETIME(AUWSurvivalGameState, WaveState);
	DOREPLIFETIME(AUWSurvivalGameState, EnemiesAlive);
	DOREPLIFETIME(AUWSurvivalGameState, EnemiesTotal);
	DOREPLIFETIME(AUWSurvivalGameState, TotalEnemiesKilled);
	DOREPLIFETIME(AUWSurvivalGameState, bCurrentWaveIsBoss);
	DOREPLIFETIME(AUWSurvivalGameState, TeamTotalScore);
	DOREPLIFETIME(AUWSurvivalGameState, CurrentDifficulty);
	DOREPLIFETIME(AUWSurvivalGameState, WaveStartTime);
	DOREPLIFETIME(AUWSurvivalGameState, RestStartTime);
	DOREPLIFETIME(AUWSurvivalGameState, RestDuration);
	DOREPLIFETIME(AUWSurvivalGameState, WaveHistory);
}

float AUWSurvivalGameState::GetCurrentWaveElapsedTime() const
{
	if (WaveState != EUWSurvivalWaveState::Active || WaveStartTime <= 0.0f)
	{
		return 0.0f;
	}
	return GetServerWorldTimeSeconds() - WaveStartTime;
}

float AUWSurvivalGameState::GetRestTimeRemaining() const
{
	if (WaveState != EUWSurvivalWaveState::Rest || RestDuration <= 0.0f)
	{
		return 0.0f;
	}
	float Elapsed = GetServerWorldTimeSeconds() - RestStartTime;
	return FMath::Max(0.0f, RestDuration - Elapsed);
}

FUWWaveResult AUWSurvivalGameState::GetWaveResult(int32 WaveNumber) const
{
	for (const FUWWaveResult& Result : WaveHistory)
	{
		if (Result.WaveNumber == WaveNumber)
		{
			return Result;
		}
	}
	return FUWWaveResult();
}

void AUWSurvivalGameState::SetWaveState(EUWSurvivalWaveState NewState)
{
	if (WaveState != NewState)
	{
		WaveState = NewState;
		OnWaveStateChanged.Broadcast(NewState);
	}
}

void AUWSurvivalGameState::SetCurrentWaveInfo(int32 InWaveNumber, int32 InTotalWaves, bool bIsBoss)
{
	CurrentWave = InWaveNumber;
	TotalWaves = InTotalWaves;
	bCurrentWaveIsBoss = bIsBoss;
}

void AUWSurvivalGameState::SetEnemyCounts(int32 InAlive, int32 InTotal)
{
	bool bChanged = (EnemiesAlive != InAlive || EnemiesTotal != InTotal);
	EnemiesAlive = InAlive;
	EnemiesTotal = InTotal;

	if (bChanged)
	{
		OnEnemyCountChanged.Broadcast(EnemiesAlive, EnemiesTotal);
	}
}

void AUWSurvivalGameState::IncrementEnemiesKilled()
{
	TotalEnemiesKilled++;
}

void AUWSurvivalGameState::RecordEnemySpawned()
{
	EnemiesAlive++;
	EnemiesTotal++;
	OnEnemyCountChanged.Broadcast(EnemiesAlive, EnemiesTotal);
}

void AUWSurvivalGameState::RecordEnemyKilled()
{
	EnemiesAlive = FMath::Max(0, EnemiesAlive - 1);
	TotalEnemiesKilled++;
	OnEnemyCountChanged.Broadcast(EnemiesAlive, EnemiesTotal);
}

void AUWSurvivalGameState::SetCurrentDifficulty(const FUWWaveDifficultyMultipliers& InDifficulty)
{
	CurrentDifficulty = InDifficulty;
}

void AUWSurvivalGameState::AddTeamTotalScore(int32 Amount)
{
	TeamTotalScore += Amount;
}

void AUWSurvivalGameState::RecordWaveStartTime()
{
	WaveStartTime = GetServerWorldTimeSeconds();
	// Reset per-wave enemy counts
	EnemiesAlive = 0;
	EnemiesTotal = 0;
}

void AUWSurvivalGameState::RecordRestStart(float Duration)
{
	RestStartTime = GetServerWorldTimeSeconds();
	RestDuration = Duration;
}

void AUWSurvivalGameState::AddWaveResult(const FUWWaveResult& Result)
{
	WaveHistory.Add(Result);
}

void AUWSurvivalGameState::CheckWinConditions()
{
	// Survival mode does not use base class time/score win conditions.
	// Win/loss is handled by AUWSurvivalGameMode (all waves cleared or all players dead).
	// Intentionally empty — do not call Super.
}

void AUWSurvivalGameState::OnRep_WaveState()
{
	OnWaveStateChanged.Broadcast(WaveState);
}

void AUWSurvivalGameState::OnRep_EnemyCounts()
{
	OnEnemyCountChanged.Broadcast(EnemiesAlive, EnemiesTotal);
}

void AUWSurvivalGameState::OnRep_CurrentWave()
{
	// Client can use this to update wave HUD
}
