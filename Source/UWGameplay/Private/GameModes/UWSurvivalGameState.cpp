// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWSurvivalGameState.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"

AUWSurvivalGameState::AUWSurvivalGameState()
{
	bReplicates = true;
}

void AUWSurvivalGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams PushParams;
	PushParams.bIsPushBased = true;

	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, CurrentWave, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, TotalWaves, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, WaveState, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, EnemiesAlive, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, EnemiesTotal, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, TotalEnemiesKilled, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, bCurrentWaveIsBoss, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, TeamTotalScore, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, CurrentDifficulty, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, WaveStartTime, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, RestStartTime, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, RestDuration, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWSurvivalGameState, WaveHistory, PushParams);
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
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, WaveState, this);
		OnWaveStateChanged.Broadcast(NewState);
	}
}

void AUWSurvivalGameState::SetCurrentWaveInfo(int32 InWaveNumber, int32 InTotalWaves, bool bIsBoss)
{
	CurrentWave = InWaveNumber;
	TotalWaves = InTotalWaves;
	bCurrentWaveIsBoss = bIsBoss;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, CurrentWave, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, TotalWaves, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, bCurrentWaveIsBoss, this);
}

void AUWSurvivalGameState::SetEnemyCounts(int32 InAlive, int32 InTotal)
{
	bool bChanged = (EnemiesAlive != InAlive || EnemiesTotal != InTotal);
	EnemiesAlive = InAlive;
	EnemiesTotal = InTotal;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, EnemiesAlive, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, EnemiesTotal, this);

	if (bChanged)
	{
		OnEnemyCountChanged.Broadcast(EnemiesAlive, EnemiesTotal);
	}
}

void AUWSurvivalGameState::IncrementEnemiesKilled()
{
	TotalEnemiesKilled++;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, TotalEnemiesKilled, this);
}

void AUWSurvivalGameState::RecordEnemySpawned()
{
	EnemiesAlive++;
	EnemiesTotal++;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, EnemiesAlive, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, EnemiesTotal, this);
	OnEnemyCountChanged.Broadcast(EnemiesAlive, EnemiesTotal);
}

void AUWSurvivalGameState::RecordEnemyKilled()
{
	EnemiesAlive = FMath::Max(0, EnemiesAlive - 1);
	TotalEnemiesKilled++;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, EnemiesAlive, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, TotalEnemiesKilled, this);
	OnEnemyCountChanged.Broadcast(EnemiesAlive, EnemiesTotal);
}

void AUWSurvivalGameState::SetCurrentDifficulty(const FUWWaveDifficultyMultipliers& InDifficulty)
{
	CurrentDifficulty = InDifficulty;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, CurrentDifficulty, this);
}

void AUWSurvivalGameState::AddTeamTotalScore(int32 Amount)
{
	TeamTotalScore += Amount;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, TeamTotalScore, this);
}

void AUWSurvivalGameState::RecordWaveStartTime()
{
	WaveStartTime = GetServerWorldTimeSeconds();
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, WaveStartTime, this);
	// Reset per-wave enemy counts
	EnemiesAlive = 0;
	EnemiesTotal = 0;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, EnemiesAlive, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, EnemiesTotal, this);
}

void AUWSurvivalGameState::RecordRestStart(float Duration)
{
	RestStartTime = GetServerWorldTimeSeconds();
	RestDuration = Duration;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, RestStartTime, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, RestDuration, this);
}

void AUWSurvivalGameState::AddWaveResult(const FUWWaveResult& Result)
{
	WaveHistory.Add(Result);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWSurvivalGameState, WaveHistory, this);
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
