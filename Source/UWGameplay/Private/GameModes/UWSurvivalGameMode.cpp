// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWSurvivalGameMode.h"
#include "GameModes/UWSurvivalGameState.h"
#include "GameModes/UWSurvivalSpawnPoint.h"
#include "GameModes/UWPlayerState.h"
#include "Core/UWGameplayTags.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"

AUWSurvivalGameMode::AUWSurvivalGameMode()
{
	// Use survival game state
	GameStateClass = AUWSurvivalGameState::StaticClass();

	// PvE: no teams, players cooperate
	NumTeams = 0;

	// Only 1 player needed for PvE
	MinPlayersToStart = 1;

	// Faster respawn in PvE
	RespawnDelay = 5.0f;

	// Enable ticking for wave management
	PrimaryActorTick.bCanEverTick = true;
}

void AUWSurvivalGameMode::BeginPlay()
{
	Super::BeginPlay();

	CollectSpawnPoints();
}

void AUWSurvivalGameMode::InitGameState()
{
	Super::InitGameState();

	if (AUWSurvivalGameState* SurvGS = GetSurvivalGameState())
	{
		SurvGS->SetCurrentWaveInfo(0, TotalWaveCount, false);
		SurvGS->MatchTimeLimit = 0.0f; // No time limit in survival
		SurvGS->ScoreLimit = 0;        // No score limit in survival
	}
}

void AUWSurvivalGameMode::StartMatch()
{
	Super::StartMatch();

	if (bAutoStartFirstWave)
	{
		if (FirstWaveDelay > 0.0f)
		{
			GetWorldTimerManager().SetTimer(FirstWaveTimerHandle, [this]()
			{
				StartNextWave();
			}, FirstWaveDelay, false);
		}
		else
		{
			StartNextWave();
		}
	}
}

void AUWSurvivalGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// No authority-only logic here beyond what timers handle.
	// Wave transitions are driven by events (enemy killed, rest timer, etc.)
}

void AUWSurvivalGameMode::OnPlayerDeath(AController* Player, AActor* Killer)
{
	if (!Player)
	{
		return;
	}

	WavePlayerDeaths++;

	AUWSurvivalGameState* SurvGS = GetSurvivalGameState();

	// Check if all players are dead (defeat condition)
	// Need to defer the check slightly to allow the death to fully process
	if (SurvGS && SurvGS->GetWaveState() == EUWSurvivalWaveState::Active)
	{
		// Use a short timer to let the death fully register before checking
		FTimerHandle DefeatCheckHandle;
		GetWorldTimerManager().SetTimer(DefeatCheckHandle, [this]()
		{
			if (AreAllPlayersDead())
			{
				HandleDefeat();
			}
		}, 0.1f, false);
	}

	// Still allow respawn via base class (RespawnDelay handles the timer)
	Super::OnPlayerDeath(Player, Killer);
}

void AUWSurvivalGameMode::OnGameEvent(const FUWScoreEventData& Event)
{
	// Route kill events through base class processing
	Super::OnGameEvent(Event);

	// Additional survival-specific event handling can go here
}

void AUWSurvivalGameMode::CollectSpawnPoints()
{
	CachedSpawnPoints.Empty();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AUWSurvivalSpawnPoint> It(World); It; ++It)
	{
		CachedSpawnPoints.Add(*It);
	}

	UE_LOG(LogTemp, Log, TEXT("UWSurvivalGameMode: Found %d spawn points"), CachedSpawnPoints.Num());
}

void AUWSurvivalGameMode::StartNextWave()
{
	if (!HasAuthority())
	{
		return;
	}

	// Clear any pending rest timer
	GetWorldTimerManager().ClearTimer(RestTimerHandle);

	int32 NextWave = CurrentWaveNumber + 1;

	// Check if we've completed all waves
	if (TotalWaveCount > 0 && NextWave > TotalWaveCount)
	{
		HandleVictory();
		return;
	}

	BeginWave(NextWave);
}

void AUWSurvivalGameMode::SkipRestPeriod()
{
	if (!HasAuthority())
	{
		return;
	}

	AUWSurvivalGameState* SurvGS = GetSurvivalGameState();
	if (SurvGS && SurvGS->GetWaveState() == EUWSurvivalWaveState::Rest)
	{
		GetWorldTimerManager().ClearTimer(RestTimerHandle);
		StartNextWave();
	}
}

void AUWSurvivalGameMode::BeginWave(int32 WaveNumber)
{
	CurrentWaveNumber = WaveNumber;
	WaveEnemiesSpawned = 0;
	WaveEnemiesKilled = 0;
	WavePlayerDeaths = 0;
	bAllEnemiesSpawned = false;
	WaveStartServerTime = GetWorld()->GetTimeSeconds();

	bool bIsBoss = IsBossWaveNumber(WaveNumber);

	// Calculate difficulty
	FUWWaveDifficultyMultipliers Difficulty = GetDifficultyForWave(WaveNumber);

	// Get wave definition
	FUWWaveDefinition WaveDef = GetWaveDefinition(WaveNumber);

	// Override difficulty if wave has explicit settings
	if (WaveDef.bUseDifficultyOverride)
	{
		Difficulty = WaveDef.DifficultyOverride;
	}

	// Flatten wave into spawnable entries
	PendingSpawns = FlattenWaveForSpawning(WaveDef, WaveNumber);
	PendingSpawnIndex = 0;
	PendingSpawnRemaining = PendingSpawns.Num() > 0 ? PendingSpawns[0].Count : 0;

	// Reset spawn point tracking
	for (AUWSurvivalSpawnPoint* SP : CachedSpawnPoints)
	{
		if (SP)
		{
			SP->ResetSpawnTracking();
		}
	}

	// Update game state
	AUWSurvivalGameState* SurvGS = GetSurvivalGameState();
	if (SurvGS)
	{
		SurvGS->SetCurrentWaveInfo(WaveNumber, TotalWaveCount, bIsBoss);
		SurvGS->SetCurrentDifficulty(Difficulty);
		SurvGS->RecordWaveStartTime();
		SurvGS->SetWaveState(EUWSurvivalWaveState::Active);
	}

	// Fire events
	OnWaveStarted.Broadcast(WaveNumber, bIsBoss);
	K2_OnWaveStarted(WaveNumber, bIsBoss);

	UE_LOG(LogTemp, Log, TEXT("UWSurvivalGameMode: Wave %d started (Boss: %s, Enemies: %d entries)"),
		WaveNumber, bIsBoss ? TEXT("Yes") : TEXT("No"), PendingSpawns.Num());

	// Start spawning enemies
	if (PendingSpawns.Num() > 0)
	{
		SpawnNextEnemy();
	}
	else
	{
		// Empty wave — immediately clear
		bAllEnemiesSpawned = true;
		HandleWaveCleared();
	}
}

FUWWaveDefinition AUWSurvivalGameMode::GetWaveDefinition(int32 WaveNumber) const
{
	bool bIsBoss = IsBossWaveNumber(WaveNumber);

	switch (WaveGenerationMode)
	{
	case EUWWaveGenerationMode::Predefined:
	{
		// Use predefined wave if available
		int32 WaveIndex = WaveNumber - 1;
		if (WaveDefinitions.IsValidIndex(WaveIndex))
		{
			return WaveDefinitions[WaveIndex];
		}
		// If we've run past the predefined waves, return empty (shouldn't happen with TotalWaveCount set correctly)
		UE_LOG(LogTemp, Warning, TEXT("UWSurvivalGameMode: No predefined wave for wave %d, returning empty"), WaveNumber);
		return FUWWaveDefinition();
	}

	case EUWWaveGenerationMode::Procedural:
	{
		return GenerateProceduralWave(WaveNumber);
	}

	case EUWWaveGenerationMode::Mixed:
	default:
	{
		// Try predefined first
		int32 WaveIndex = WaveNumber - 1;
		if (WaveDefinitions.IsValidIndex(WaveIndex) && WaveDefinitions[WaveIndex].IsPredefined())
		{
			return WaveDefinitions[WaveIndex];
		}
		// Fall back to procedural
		return GenerateProceduralWave(WaveNumber);
	}
	}
}

FUWWaveDefinition AUWSurvivalGameMode::GenerateProceduralWave(int32 WaveNumber) const
{
	FUWWaveDefinition Wave;
	Wave.bBossWave = IsBossWaveNumber(WaveNumber);
	Wave.RestDuration = Wave.bBossWave ? BossRestDuration : DefaultRestDuration;

	int32 Budget = GetBudgetForWave(WaveNumber);

	// Filter enemy pool to eligible entries for this wave
	TArray<const FUWEnemySpawnEntry*> Eligible;
	float TotalWeight = 0.0f;

	for (const FUWEnemySpawnEntry& Entry : EnemyPool)
	{
		if (!Entry.EnemyClass)
		{
			continue;
		}

		if (Entry.MinWave > WaveNumber)
		{
			continue;
		}

		Eligible.Add(&Entry);
		TotalWeight += Entry.SelectionWeight;
	}

	if (Eligible.Num() == 0 || TotalWeight <= 0.0f)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWSurvivalGameMode: No eligible enemies for wave %d"), WaveNumber);
		return Wave;
	}

	// Spend the budget by randomly selecting enemies
	int32 RemainingBudget = Budget;
	int32 SafetyCounter = 1000; // Prevent infinite loop

	while (RemainingBudget > 0 && SafetyCounter > 0)
	{
		SafetyCounter--;

		// Find the cheapest available enemy
		int32 CheapestCost = INT_MAX;
		for (const FUWEnemySpawnEntry* Entry : Eligible)
		{
			CheapestCost = FMath::Min(CheapestCost, Entry->SpawnCost);
		}

		if (CheapestCost > RemainingBudget)
		{
			break; // Can't afford anything
		}

		// Weighted random selection
		float Roll = FMath::FRand() * TotalWeight;
		float Accumulated = 0.0f;
		const FUWEnemySpawnEntry* Selected = Eligible[0];

		for (const FUWEnemySpawnEntry* Entry : Eligible)
		{
			Accumulated += Entry->SelectionWeight;
			if (Roll <= Accumulated)
			{
				Selected = Entry;
				break;
			}
		}

		// Check if we can afford this enemy
		if (Selected->SpawnCost > RemainingBudget)
		{
			// Try to find one we can afford
			bool bFoundAffordable = false;
			for (const FUWEnemySpawnEntry* Entry : Eligible)
			{
				if (Entry->SpawnCost <= RemainingBudget)
				{
					Selected = Entry;
					bFoundAffordable = true;
					break;
				}
			}
			if (!bFoundAffordable)
			{
				break;
			}
		}

		// Add the selected enemy to the wave
		// Check if we already have an entry for this class to merge counts
		bool bMerged = false;
		for (FUWEnemySpawnEntry& Existing : Wave.Enemies)
		{
			if (Existing.EnemyClass == Selected->EnemyClass)
			{
				Existing.Count++;
				bMerged = true;
				break;
			}
		}

		if (!bMerged)
		{
			FUWEnemySpawnEntry NewEntry;
			NewEntry.EnemyClass = Selected->EnemyClass;
			NewEntry.Count = 1;
			NewEntry.SpawnCost = Selected->SpawnCost;
			NewEntry.SpawnDelay = Selected->SpawnDelay;
			NewEntry.EnemyTypeTag = Selected->EnemyTypeTag;
			NewEntry.MinWave = Selected->MinWave;
			NewEntry.SelectionWeight = Selected->SelectionWeight;
			Wave.Enemies.Add(NewEntry);
		}

		RemainingBudget -= Selected->SpawnCost;
	}

	Wave.WaveBudget = Budget;
	return Wave;
}

TArray<FUWEnemySpawnEntry> AUWSurvivalGameMode::FlattenWaveForSpawning(const FUWWaveDefinition& Wave, int32 WaveNumber) const
{
	TArray<FUWEnemySpawnEntry> Result;

	FUWWaveDifficultyMultipliers Difficulty = GetDifficultyForWave(WaveNumber);
	if (Wave.bUseDifficultyOverride)
	{
		Difficulty = Wave.DifficultyOverride;
	}

	for (const FUWEnemySpawnEntry& Entry : Wave.Enemies)
	{
		if (!Entry.EnemyClass)
		{
			continue;
		}

		FUWEnemySpawnEntry Flattened = Entry;

		// Apply count multiplier from difficulty scaling
		int32 ScaledCount = FMath::RoundToInt(static_cast<float>(Entry.Count) * Difficulty.CountMultiplier);
		Flattened.Count = FMath::Max(1, ScaledCount);

		Result.Add(Flattened);
	}

	return Result;
}

void AUWSurvivalGameMode::SpawnNextEnemy()
{
	if (!HasAuthority())
	{
		return;
	}

	AUWSurvivalGameState* SurvGS = GetSurvivalGameState();
	if (!SurvGS || SurvGS->GetWaveState() != EUWSurvivalWaveState::Active)
	{
		return;
	}

	// Check concurrent enemy limit
	if (MaxConcurrentEnemies > 0 && SurvGS->GetEnemiesAlive() >= MaxConcurrentEnemies)
	{
		// Retry later
		GetWorldTimerManager().SetTimer(SpawnTimerHandle, this, &AUWSurvivalGameMode::SpawnNextEnemy, SpawnInterval, false);
		return;
	}

	// Get the current spawn entry
	if (!PendingSpawns.IsValidIndex(PendingSpawnIndex))
	{
		bAllEnemiesSpawned = true;
		// If all enemies are already dead too, wave is cleared
		if (WaveEnemiesKilled >= WaveEnemiesSpawned && WaveEnemiesSpawned > 0)
		{
			HandleWaveCleared();
		}
		return;
	}

	const FUWEnemySpawnEntry& CurrentEntry = PendingSpawns[PendingSpawnIndex];
	bool bIsBoss = IsBossWaveNumber(CurrentWaveNumber);

	// Pick a spawn point
	AUWSurvivalSpawnPoint* SpawnPoint = PickSpawnPoint(CurrentEntry.EnemyTypeTag, bIsBoss);

	if (SpawnPoint)
	{
		APawn* SpawnedEnemy = SpawnEnemyAtPoint(CurrentEntry, SpawnPoint);
		if (SpawnedEnemy)
		{
			WaveEnemiesSpawned++;
			SpawnPoint->NotifyEnemySpawned();
			SurvGS->RecordEnemySpawned();
		}
	}
	else
	{
		// No valid spawn point available — still count as spawned for progress tracking
		// but log a warning. In production, you might want to queue and retry.
		UE_LOG(LogTemp, Warning, TEXT("UWSurvivalGameMode: No valid spawn point for enemy type '%s'"),
			*CurrentEntry.EnemyTypeTag.ToString());
		WaveEnemiesSpawned++;
		SurvGS->RecordEnemySpawned();
	}

	// Decrement remaining count for current entry
	PendingSpawnRemaining--;

	if (PendingSpawnRemaining <= 0)
	{
		// Move to next entry
		PendingSpawnIndex++;
		if (PendingSpawns.IsValidIndex(PendingSpawnIndex))
		{
			PendingSpawnRemaining = PendingSpawns[PendingSpawnIndex].Count;
		}
	}

	// Check if there are more enemies to spawn
	if (PendingSpawnIndex < PendingSpawns.Num() && PendingSpawnRemaining > 0)
	{
		float Delay = CurrentEntry.SpawnDelay > 0.0f ? CurrentEntry.SpawnDelay : SpawnInterval;
		GetWorldTimerManager().SetTimer(SpawnTimerHandle, this, &AUWSurvivalGameMode::SpawnNextEnemy, Delay, false);
	}
	else
	{
		bAllEnemiesSpawned = true;
		UE_LOG(LogTemp, Log, TEXT("UWSurvivalGameMode: All %d enemies spawned for wave %d"), WaveEnemiesSpawned, CurrentWaveNumber);

		// Check if wave is already cleared (all enemies killed as they spawned)
		if (WaveEnemiesKilled >= WaveEnemiesSpawned && WaveEnemiesSpawned > 0)
		{
			HandleWaveCleared();
		}
	}
}

AUWSurvivalSpawnPoint* AUWSurvivalGameMode::PickSpawnPoint(const FGameplayTag& EnemyTypeTag, bool bBoss) const
{
	TArray<AUWSurvivalSpawnPoint*> ValidPoints;
	float TotalWeight = 0.0f;

	for (AUWSurvivalSpawnPoint* SP : CachedSpawnPoints)
	{
		if (!SP || !SP->IsAvailableForSpawn())
		{
			continue;
		}

		if (!SP->MatchesEnemyType(EnemyTypeTag))
		{
			continue;
		}

		ValidPoints.Add(SP);
		TotalWeight += SP->SpawnWeight;
	}

	if (ValidPoints.Num() == 0)
	{
		return nullptr;
	}

	// Weighted random selection
	float Roll = FMath::FRand() * TotalWeight;
	float Accumulated = 0.0f;

	for (AUWSurvivalSpawnPoint* SP : ValidPoints)
	{
		Accumulated += SP->SpawnWeight;
		if (Roll <= Accumulated)
		{
			return SP;
		}
	}

	// Fallback to last valid point
	return ValidPoints.Last();
}

APawn* AUWSurvivalGameMode::SpawnEnemyAtPoint(const FUWEnemySpawnEntry& Entry, AUWSurvivalSpawnPoint* SpawnPoint)
{
	if (!Entry.EnemyClass || !SpawnPoint)
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	FTransform SpawnTransform = SpawnPoint->GetSpawnTransform();

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	APawn* SpawnedPawn = World->SpawnActor<APawn>(Entry.EnemyClass, SpawnTransform, SpawnParams);

	if (SpawnedPawn)
	{
		// Apply difficulty multipliers to the spawned enemy.
		// The game mode stores current difficulty in the game state; individual enemy
		// implementations should read from AUWSurvivalGameState::GetCurrentDifficulty()
		// at BeginPlay or via a shared interface. The game mode does not modify pawn
		// properties directly because enemy class implementations vary.
		// (Health/damage/speed scaling is the responsibility of the enemy's own systems,
		//  reading the replicated difficulty struct from game state.)

		// Spawn an AI controller if the pawn doesn't have one
		if (!SpawnedPawn->GetController())
		{
			SpawnedPawn->SpawnDefaultController();
		}
	}

	return SpawnedPawn;
}

void AUWSurvivalGameMode::ReportEnemyKilled(APawn* Enemy, AController* Killer, AUWSurvivalSpawnPoint* SpawnPoint)
{
	if (!HasAuthority())
	{
		return;
	}

	WaveEnemiesKilled++;

	// Update spawn point tracking
	if (SpawnPoint)
	{
		SpawnPoint->NotifyEnemyKilled();
	}

	// Update game state
	AUWSurvivalGameState* SurvGS = GetSurvivalGameState();
	if (SurvGS)
	{
		SurvGS->RecordEnemyKilled();
	}

	// Award points to the killer
	if (Killer)
	{
		if (AUWPlayerState* KillerPS = Cast<AUWPlayerState>(Killer->PlayerState))
		{
			bool bBossKill = IsBossWaveNumber(CurrentWaveNumber) && Enemy != nullptr;
			int32 Points = bBossKill ? PointsPerBossKill : PointsPerKill;
			KillerPS->AddScore(Points);

			if (SurvGS)
			{
				SurvGS->AddTeamTotalScore(Points);
			}
		}
	}

	// Fire events
	OnEnemyKilled.Broadcast(Enemy, Killer);
	K2_OnEnemyKilled(Enemy, Killer);

	// Check if wave is cleared
	if (bAllEnemiesSpawned && WaveEnemiesKilled >= WaveEnemiesSpawned)
	{
		HandleWaveCleared();
	}
}

void AUWSurvivalGameMode::HandleWaveCleared()
{
	if (!HasAuthority())
	{
		return;
	}

	// Stop any pending spawn timers
	GetWorldTimerManager().ClearTimer(SpawnTimerHandle);

	float ClearTime = GetWorld()->GetTimeSeconds() - WaveStartServerTime;
	bool bFlawless = (WavePlayerDeaths == 0);

	// Record wave result
	FUWWaveResult Result;
	Result.WaveNumber = CurrentWaveNumber;
	Result.TotalEnemiesSpawned = WaveEnemiesSpawned;
	Result.ClearTime = ClearTime;
	Result.PlayerDeaths = WavePlayerDeaths;
	Result.bWasBossWave = IsBossWaveNumber(CurrentWaveNumber);

	// Calculate and award wave clear bonus
	int32 WaveBonus = CalculateWaveClearBonus(CurrentWaveNumber, bFlawless);
	Result.ScoreEarned = WaveBonus;

	// Distribute bonus to all players
	if (WaveBonus > 0)
	{
		AUWSurvivalGameState* SurvGS = GetSurvivalGameState();

		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			if (APlayerController* PC = It->Get())
			{
				if (AUWPlayerState* PS = Cast<AUWPlayerState>(PC->PlayerState))
				{
					PS->AddScore(WaveBonus);
				}
			}
		}

		if (SurvGS)
		{
			SurvGS->AddTeamTotalScore(WaveBonus);
		}
	}

	// Store result
	AUWSurvivalGameState* SurvGS = GetSurvivalGameState();
	if (SurvGS)
	{
		SurvGS->AddWaveResult(Result);
	}

	// Fire events
	OnWaveCleared.Broadcast(CurrentWaveNumber, ClearTime);
	K2_OnWaveCleared(CurrentWaveNumber, ClearTime);

	UE_LOG(LogTemp, Log, TEXT("UWSurvivalGameMode: Wave %d cleared in %.1fs (Deaths: %d, Bonus: %d%s)"),
		CurrentWaveNumber, ClearTime, WavePlayerDeaths, WaveBonus,
		bFlawless ? TEXT(", FLAWLESS") : TEXT(""));

	// Check if this was the last wave
	if (TotalWaveCount > 0 && CurrentWaveNumber >= TotalWaveCount)
	{
		HandleVictory();
		return;
	}

	// Get rest duration for this wave
	FUWWaveDefinition WaveDef = GetWaveDefinition(CurrentWaveNumber);
	float RestTime = WaveDef.RestDuration > 0.0f ? WaveDef.RestDuration : DefaultRestDuration;

	if (IsBossWaveNumber(CurrentWaveNumber))
	{
		RestTime = FMath::Max(RestTime, BossRestDuration);
	}

	BeginRestPeriod(RestTime);
}

void AUWSurvivalGameMode::BeginRestPeriod(float Duration)
{
	AUWSurvivalGameState* SurvGS = GetSurvivalGameState();
	if (SurvGS)
	{
		SurvGS->RecordRestStart(Duration);
		SurvGS->SetWaveState(EUWSurvivalWaveState::Rest);
	}

	GetWorldTimerManager().SetTimer(RestTimerHandle, this, &AUWSurvivalGameMode::OnRestPeriodComplete, Duration, false);
}

void AUWSurvivalGameMode::OnRestPeriodComplete()
{
	StartNextWave();
}

bool AUWSurvivalGameMode::AreAllPlayersDead() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return true;
	}

	bool bAnyAlive = false;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		APawn* PlayerPawn = PC->GetPawn();
		if (IsValid(PlayerPawn))
		{
			bAnyAlive = true;
			break;
		}
	}

	return !bAnyAlive;
}

void AUWSurvivalGameMode::HandleDefeat()
{
	// Stop all spawning
	GetWorldTimerManager().ClearTimer(SpawnTimerHandle);
	GetWorldTimerManager().ClearTimer(RestTimerHandle);
	GetWorldTimerManager().ClearTimer(FirstWaveTimerHandle);

	AUWSurvivalGameState* SurvGS = GetSurvivalGameState();
	int32 TotalScore = SurvGS ? SurvGS->GetTeamTotalScore() : 0;

	if (SurvGS)
	{
		SurvGS->SetWaveState(EUWSurvivalWaveState::Defeat);
	}

	// Fire events
	OnSurvivalDefeat.Broadcast(CurrentWaveNumber, TotalScore);
	K2_OnSurvivalDefeat(CurrentWaveNumber);

	UE_LOG(LogTemp, Log, TEXT("UWSurvivalGameMode: DEFEAT on wave %d. Total score: %d"), CurrentWaveNumber, TotalScore);

	// End the match
	EndMatch();
}

void AUWSurvivalGameMode::HandleVictory()
{
	// Stop all timers
	GetWorldTimerManager().ClearTimer(SpawnTimerHandle);
	GetWorldTimerManager().ClearTimer(RestTimerHandle);
	GetWorldTimerManager().ClearTimer(FirstWaveTimerHandle);

	AUWSurvivalGameState* SurvGS = GetSurvivalGameState();
	if (SurvGS)
	{
		SurvGS->SetWaveState(EUWSurvivalWaveState::Complete);
	}

	// Fire events
	OnAllWavesComplete.Broadcast(CurrentWaveNumber);
	K2_OnAllWavesComplete(CurrentWaveNumber);

	UE_LOG(LogTemp, Log, TEXT("UWSurvivalGameMode: VICTORY! All %d waves cleared."), CurrentWaveNumber);

	// End the match
	EndMatch();
}

bool AUWSurvivalGameMode::IsBossWaveNumber(int32 WaveNumber) const
{
	if (BossWaveFrequency <= 0)
	{
		return false;
	}
	return (WaveNumber % BossWaveFrequency) == 0;
}

FUWWaveDifficultyMultipliers AUWSurvivalGameMode::GetDifficultyForWave(int32 WaveNumber) const
{
	FUWWaveDifficultyMultipliers Difficulty;

	// Wave 1 = base difficulty (1.0), subsequent waves scale up
	float WaveFactor = static_cast<float>(FMath::Max(0, WaveNumber - 1));

	Difficulty.HealthMultiplier = FMath::Min(FMath::Pow(HealthScalePerWave, WaveFactor), MaxDifficultyMultiplier);
	Difficulty.DamageMultiplier = FMath::Min(FMath::Pow(DamageScalePerWave, WaveFactor), MaxDifficultyMultiplier);
	Difficulty.SpeedMultiplier = FMath::Min(FMath::Pow(SpeedScalePerWave, WaveFactor), MaxDifficultyMultiplier);
	Difficulty.CountMultiplier = FMath::Min(FMath::Pow(CountScalePerWave, WaveFactor), MaxDifficultyMultiplier);

	return Difficulty;
}

int32 AUWSurvivalGameMode::GetBudgetForWave(int32 WaveNumber) const
{
	// Base budget + additive scaling
	float Budget = static_cast<float>(BaseBudget + BudgetPerWave * (WaveNumber - 1));

	// Multiplicative scaling
	float WaveFactor = static_cast<float>(FMath::Max(0, WaveNumber - 1));
	Budget *= FMath::Pow(BudgetMultiplierPerWave, WaveFactor);

	// Player count scaling
	int32 NumPlayers = GetPlayerCount();
	if (NumPlayers > 1)
	{
		Budget += static_cast<float>(BudgetPerExtraPlayer * (NumPlayers - 1));
	}

	// Boss wave multiplier
	if (IsBossWaveNumber(WaveNumber))
	{
		Budget *= BossBudgetMultiplier;
	}

	return FMath::RoundToInt(Budget);
}

int32 AUWSurvivalGameMode::GetPlayerCount() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return 1;
	}

	int32 Count = 0;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (It->Get())
		{
			Count++;
		}
	}
	return FMath::Max(1, Count);
}

int32 AUWSurvivalGameMode::CalculateWaveClearBonus(int32 WaveNumber, bool bFlawless) const
{
	int32 Bonus = WaveClearBonus + FMath::RoundToInt(static_cast<float>(WaveClearBonus) * static_cast<float>(WaveNumber) * WaveClearBonusScale);

	if (bFlawless)
	{
		Bonus += FlawlessWaveBonus;
	}

	return Bonus;
}

AUWSurvivalGameState* AUWSurvivalGameMode::GetSurvivalGameState() const
{
	return Cast<AUWSurvivalGameState>(GameState);
}
