// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWTowerDefenseGameMode.h"
#include "Objects/UWTDLane.h"
#include "Objects/UWTowerBase.h"
#include "Tags/UWTowerDefenseTags.h"
#include "Components/SplineComponent.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "UWGameplay.h"

DECLARE_LOG_CATEGORY_EXTERN(LogUWTDMode, Log, All);
DEFINE_LOG_CATEGORY(LogUWTDMode);

AUWTowerDefenseGameMode::AUWTowerDefenseGameMode()
{
	// TD is cooperative, no teams needed
	NumTeams = 0;

	// Only 1 player needed
	MinPlayersToStart = 1;

	// No respawn in TD — players don't die, towers protect
	RespawnDelay = 0.0f;

	// Ticking not needed — we use timers
	PrimaryActorTick.bCanEverTick = false;
}

void AUWTowerDefenseGameMode::BeginPlay()
{
	Super::BeginPlay();

	CollectLanes();

	// Initialize economy
	CurrentLives = StartingLives;
	CurrentGold = StartingGold;
}

void AUWTowerDefenseGameMode::StartMatch()
{
	Super::StartMatch();

	UE_LOG(LogUWTDMode, Log, TEXT("Tower Defense match started. Gold: %d, Lives: %d, Waves: %d, Lanes: %d"),
		CurrentGold, CurrentLives, TotalWaves, Lanes.Num());

	// Start first wave after the intermission interval (setup phase)
	if (WaveInterval > 0.0f)
	{
		GetWorldTimerManager().SetTimer(WaveIntervalTimerHandle, this,
			&AUWTowerDefenseGameMode::StartNextWave, WaveInterval, false);
	}
	else
	{
		StartNextWave();
	}
}

void AUWTowerDefenseGameMode::CollectLanes()
{
	if (Lanes.Num() > 0)
	{
		return; // Already configured in editor
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AUWTDLane> It(World); It; ++It)
	{
		Lanes.Add(*It);
	}

	// Sort by lane index for predictable ordering
	Lanes.Sort([](const TObjectPtr<AUWTDLane>& A, const TObjectPtr<AUWTDLane>& B)
	{
		if (!A || !B)
		{
			return false;
		}
		return A->LaneIndex < B->LaneIndex;
	});

	UE_LOG(LogUWTDMode, Log, TEXT("Collected %d TD lanes from level"), Lanes.Num());
}

AUWTDLane* AUWTowerDefenseGameMode::FindLaneByIndex(int32 InLaneIndex) const
{
	for (const TObjectPtr<AUWTDLane>& Lane : Lanes)
	{
		if (Lane && Lane->LaneIndex == InLaneIndex)
		{
			return Lane.Get();
		}
	}

	// Fallback: use first lane if the requested index doesn't exist
	if (Lanes.Num() > 0 && Lanes[0])
	{
		UE_LOG(LogUWTDMode, Warning, TEXT("Lane index %d not found, falling back to lane 0"), InLaneIndex);
		return Lanes[0].Get();
	}

	return nullptr;
}

// ========== Wave Management ==========

void AUWTowerDefenseGameMode::StartNextWave()
{
	if (!HasAuthority())
	{
		return;
	}

	// Clear any pending intermission timer
	GetWorldTimerManager().ClearTimer(WaveIntervalTimerHandle);

	int32 NextWave = CurrentWave + 1;

	// Check if we've completed all waves
	if (TotalWaves > 0 && NextWave > TotalWaves)
	{
		CheckVictory();
		return;
	}

	CurrentWave = NextWave;
	WaveEnemiesSpawned = 0;
	WaveEnemiesKilled = 0;
	bAllEnemiesSpawned = false;

	// Get spawn configs for this wave
	PendingSpawnConfigs = GetWaveSpawnConfigs(CurrentWave);
	PendingConfigIndex = 0;
	PendingSpawnRemaining = PendingSpawnConfigs.Num() > 0 ? PendingSpawnConfigs[0].Count : 0;

	UE_LOG(LogUWTDMode, Log, TEXT("Wave %d started (%d spawn groups)"),
		CurrentWave, PendingSpawnConfigs.Num());

	OnWaveStarted.Broadcast(CurrentWave);
	K2_OnTDWaveStarted(CurrentWave);

	if (PendingSpawnConfigs.Num() > 0)
	{
		BeginWaveSpawning();
	}
	else
	{
		// Empty wave — immediately complete
		bAllEnemiesSpawned = true;
		CheckWaveComplete();
	}
}

TArray<FUWTDWaveConfig> AUWTowerDefenseGameMode::GetWaveSpawnConfigs(int32 WaveNumber) const
{
	// If we have predefined wave configs and are still within range, use them
	if (WaveConfigs.Num() > 0)
	{
		// Collect all configs that belong to this wave.
		// For simple setup: all WaveConfigs are for every wave.
		// For advanced: if WaveNumber-1 < WaveConfigs.Num(), use those specific entries.
		// We treat WaveConfigs as the template for wave 1, and auto-scale for later waves.
		// If multiple configs exist, they define multiple spawn groups per wave.
		if (WaveNumber <= 1)
		{
			return WaveConfigs;
		}

		// Scale existing configs based on wave number
		TArray<FUWTDWaveConfig> Scaled;
		for (const FUWTDWaveConfig& Config : WaveConfigs)
		{
			FUWTDWaveConfig ScaledConfig = Config;
			// Scale count: +20% per wave (compounding)
			float CountScale = FMath::Pow(1.2f, static_cast<float>(WaveNumber - 1));
			ScaledConfig.Count = FMath::Max(1, FMath::RoundToInt(static_cast<float>(Config.Count) * CountScale));
			// Speed increases slightly per wave
			float SpeedScale = 1.0f + 0.05f * static_cast<float>(WaveNumber - 1);
			ScaledConfig.SpeedMultiplier = Config.SpeedMultiplier * FMath::Min(SpeedScale, 2.0f);
			Scaled.Add(ScaledConfig);
		}
		return Scaled;
	}

	// No predefined configs — generate procedural ones
	return GenerateProceduralWaveConfigs(WaveNumber);
}

TArray<FUWTDWaveConfig> AUWTowerDefenseGameMode::GenerateProceduralWaveConfigs(int32 WaveNumber) const
{
	TArray<FUWTDWaveConfig> Result;

	// Without predefined configs, we can't know enemy classes.
	// Log a warning — designers should provide at least one WaveConfig.
	UE_LOG(LogUWTDMode, Warning,
		TEXT("No WaveConfigs defined for TD wave %d. Provide WaveConfigs with at least one EnemyClass."),
		WaveNumber);

	return Result;
}

void AUWTowerDefenseGameMode::BeginWaveSpawning()
{
	// Spawn the first enemy immediately, then schedule subsequent spawns
	SpawnNextEnemy();
}

void AUWTowerDefenseGameMode::SpawnNextEnemy()
{
	if (!HasAuthority())
	{
		return;
	}

	if (!PendingSpawnConfigs.IsValidIndex(PendingConfigIndex))
	{
		bAllEnemiesSpawned = true;
		UE_LOG(LogUWTDMode, Log, TEXT("All %d enemies spawned for wave %d"), WaveEnemiesSpawned, CurrentWave);
		CheckWaveComplete();
		return;
	}

	const FUWTDWaveConfig& Config = PendingSpawnConfigs[PendingConfigIndex];

	// Find the lane for this spawn group
	AUWTDLane* Lane = FindLaneByIndex(Config.LaneIndex);

	if (Lane && Config.EnemyClass)
	{
		APawn* SpawnedEnemy = SpawnEnemyOnLane(Config, Lane);
		if (SpawnedEnemy)
		{
			WaveEnemiesSpawned++;
			EnemiesAlive++;
		}
	}
	else
	{
		if (!Lane)
		{
			UE_LOG(LogUWTDMode, Warning, TEXT("No lane found for lane index %d"), Config.LaneIndex);
		}
		if (!Config.EnemyClass)
		{
			UE_LOG(LogUWTDMode, Warning, TEXT("No EnemyClass set for wave config at index %d"), PendingConfigIndex);
		}
		// Count as spawned to avoid infinite loop
		WaveEnemiesSpawned++;
		EnemiesAlive++;
	}

	// Decrement remaining count for current config entry
	PendingSpawnRemaining--;

	if (PendingSpawnRemaining <= 0)
	{
		// Move to next config entry
		PendingConfigIndex++;
		if (PendingSpawnConfigs.IsValidIndex(PendingConfigIndex))
		{
			PendingSpawnRemaining = PendingSpawnConfigs[PendingConfigIndex].Count;
		}
	}

	// Schedule next spawn
	if (PendingConfigIndex < PendingSpawnConfigs.Num() && PendingSpawnRemaining > 0)
	{
		float Delay = Config.SpawnInterval;
		GetWorldTimerManager().SetTimer(SpawnTimerHandle, this,
			&AUWTowerDefenseGameMode::SpawnNextEnemy, Delay, false);
	}
	else
	{
		bAllEnemiesSpawned = true;
		UE_LOG(LogUWTDMode, Log, TEXT("All %d enemies spawned for wave %d"), WaveEnemiesSpawned, CurrentWave);
		CheckWaveComplete();
	}
}

APawn* AUWTowerDefenseGameMode::SpawnEnemyOnLane(const FUWTDWaveConfig& Config, AUWTDLane* Lane)
{
	if (!Config.EnemyClass || !Lane)
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const FVector SpawnLoc = Lane->GetStartLocation();
	const FRotator SpawnRot = Lane->GetRotationAtDistance(0.0f);
	const FTransform SpawnTransform(SpawnRot, SpawnLoc);

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	APawn* SpawnedPawn = World->SpawnActor<APawn>(Config.EnemyClass, SpawnTransform, SpawnParams);
	if (SpawnedPawn)
	{
		// Spawn an AI controller if needed
		if (!SpawnedPawn->GetController())
		{
			SpawnedPawn->SpawnDefaultController();
		}

		UE_LOG(LogUWTDMode, Verbose, TEXT("Spawned %s on lane %d at %s"),
			*SpawnedPawn->GetName(), Lane->LaneIndex, *SpawnLoc.ToString());
	}

	return SpawnedPawn;
}

// ========== Enemy Events ==========

void AUWTowerDefenseGameMode::OnEnemyKilled(AActor* Enemy)
{
	if (!HasAuthority())
	{
		return;
	}

	EnemiesAlive = FMath::Max(0, EnemiesAlive - 1);
	WaveEnemiesKilled++;

	// Award kill gold
	SetGold(CurrentGold + GoldPerKill);

	UE_LOG(LogUWTDMode, Verbose, TEXT("Enemy killed. Alive: %d, Killed this wave: %d/%d, Gold: %d"),
		EnemiesAlive, WaveEnemiesKilled, WaveEnemiesSpawned, CurrentGold);

	// Destroy the enemy actor if still valid
	if (IsValid(Enemy))
	{
		Enemy->Destroy();
	}

	CheckWaveComplete();
}

void AUWTowerDefenseGameMode::OnEnemyReachedEnd(AActor* Enemy)
{
	if (!HasAuthority())
	{
		return;
	}

	EnemiesAlive = FMath::Max(0, EnemiesAlive - 1);
	WaveEnemiesKilled++; // Counts toward wave completion tracking

	// Subtract a life
	SetLives(CurrentLives - 1);

	UE_LOG(LogUWTDMode, Log, TEXT("Enemy reached end! Lives: %d, Alive: %d"),
		CurrentLives, EnemiesAlive);

	// Destroy the enemy
	if (IsValid(Enemy))
	{
		Enemy->Destroy();
	}

	// Check defeat first (lives may be 0)
	CheckDefeat();

	// If not defeated, check wave completion
	if (CurrentLives > 0)
	{
		CheckWaveComplete();
	}
}

// ========== Wave Completion ==========

void AUWTowerDefenseGameMode::CheckWaveComplete()
{
	if (!bAllEnemiesSpawned)
	{
		return;
	}

	if (EnemiesAlive > 0)
	{
		return;
	}

	// Wave cleared
	UE_LOG(LogUWTDMode, Log, TEXT("Wave %d cleared!"), CurrentWave);

	// Award wave completion gold
	SetGold(CurrentGold + GoldPerWave);

	OnWaveCleared.Broadcast(CurrentWave);
	K2_OnTDWaveCleared(CurrentWave);

	// Check if this was the last wave
	if (TotalWaves > 0 && CurrentWave >= TotalWaves)
	{
		HandleVictory();
		return;
	}

	// Start intermission timer for next wave
	GetWorldTimerManager().SetTimer(WaveIntervalTimerHandle, this,
		&AUWTowerDefenseGameMode::StartNextWave, WaveInterval, false);
}

void AUWTowerDefenseGameMode::CheckDefeat()
{
	if (CurrentLives <= 0)
	{
		HandleDefeat();
	}
}

void AUWTowerDefenseGameMode::CheckVictory()
{
	// Victory: all waves complete and no enemies alive
	if (TotalWaves > 0 && CurrentWave >= TotalWaves && EnemiesAlive <= 0)
	{
		HandleVictory();
	}
}

void AUWTowerDefenseGameMode::HandleDefeat()
{
	// Stop all spawning
	GetWorldTimerManager().ClearTimer(SpawnTimerHandle);
	GetWorldTimerManager().ClearTimer(WaveIntervalTimerHandle);

	UE_LOG(LogUWTDMode, Log, TEXT("DEFEAT on wave %d. Lives: %d, Gold: %d"),
		CurrentWave, CurrentLives, CurrentGold);

	OnDefeat.Broadcast();
	K2_OnTDDefeat();

	EndMatch();
}

void AUWTowerDefenseGameMode::HandleVictory()
{
	// Stop all timers
	GetWorldTimerManager().ClearTimer(SpawnTimerHandle);
	GetWorldTimerManager().ClearTimer(WaveIntervalTimerHandle);

	UE_LOG(LogUWTDMode, Log, TEXT("VICTORY! All %d waves cleared. Lives: %d, Gold: %d"),
		CurrentWave, CurrentLives, CurrentGold);

	OnVictory.Broadcast();
	K2_OnTDVictory();

	EndMatch();
}

// ========== Tower Management ==========

bool AUWTowerDefenseGameMode::CanPlaceTower(TSubclassOf<AUWTowerBase> InTowerClass, const FVector& InLocation) const
{
	if (!InTowerClass)
	{
		return false;
	}

	// Get the default object to read the placement cost
	const AUWTowerBase* TowerCDO = InTowerClass.GetDefaultObject();
	if (!TowerCDO)
	{
		return false;
	}

	if (CurrentGold < TowerCDO->PlacementCost)
	{
		return false;
	}

	// Check that the location is not too close to a lane path (prevent blocking)
	for (const TObjectPtr<AUWTDLane>& Lane : Lanes)
	{
		if (!Lane || !Lane->LanePath)
		{
			continue;
		}

		// Find closest point on the spline to the placement location
		const float ClosestInputKey = Lane->LanePath->FindInputKeyClosestToWorldLocation(InLocation);
		const FVector ClosestPoint = Lane->LanePath->GetLocationAtSplineInputKey(ClosestInputKey, ESplineCoordinateSpace::World);
		const float DistToLane = FVector::Dist(InLocation, ClosestPoint);

		// Minimum distance from lane to prevent placing towers ON the path
		static constexpr float MinLaneDistance = 100.0f;
		if (DistToLane < MinLaneDistance)
		{
			return false;
		}
	}

	return true;
}

AUWTowerBase* AUWTowerDefenseGameMode::PlaceTower(TSubclassOf<AUWTowerBase> InTowerClass, const FVector& InLocation)
{
	if (!HasAuthority())
	{
		return nullptr;
	}

	if (!CanPlaceTower(InTowerClass, InLocation))
	{
		return nullptr;
	}

	const AUWTowerBase* TowerCDO = InTowerClass.GetDefaultObject();
	if (!TowerCDO)
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	// Deduct gold
	SetGold(CurrentGold - TowerCDO->PlacementCost);

	// Spawn the tower
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AUWTowerBase* NewTower = World->SpawnActor<AUWTowerBase>(InTowerClass, FTransform(FRotator::ZeroRotator, InLocation), SpawnParams);
	if (NewTower)
	{
		PlacedTowers.Add(NewTower);

		UE_LOG(LogUWTDMode, Log, TEXT("Placed tower %s at %s. Gold remaining: %d"),
			*NewTower->GetName(), *InLocation.ToString(), CurrentGold);
	}

	return NewTower;
}

bool AUWTowerDefenseGameMode::CanUpgradeTower(AUWTowerBase* InTower) const
{
	if (!InTower)
	{
		return false;
	}

	if (InTower->UpgradeLevel >= InTower->MaxUpgradeLevel)
	{
		return false;
	}

	if (CurrentGold < InTower->UpgradeCost)
	{
		return false;
	}

	return true;
}

void AUWTowerDefenseGameMode::SellTower(AUWTowerBase* InTower)
{
	if (!HasAuthority() || !InTower)
	{
		return;
	}

	const int32 RefundAmount = InTower->GetSellValue();

	// Refund gold
	SetGold(CurrentGold + RefundAmount);

	// Fire tower sold event before destruction
	InTower->OnTowerSold.Broadcast(InTower, RefundAmount);

	UE_LOG(LogUWTDMode, Log, TEXT("Sold tower %s for %d gold. Gold: %d"),
		*InTower->GetName(), RefundAmount, CurrentGold);

	// Remove from tracking and destroy
	PlacedTowers.Remove(InTower);
	InTower->Destroy();
}

// ========== Economy Helpers ==========

void AUWTowerDefenseGameMode::SetGold(int32 NewGold)
{
	CurrentGold = FMath::Max(0, NewGold);
	OnGoldChanged.Broadcast(CurrentGold);
}

void AUWTowerDefenseGameMode::SetLives(int32 NewLives)
{
	CurrentLives = FMath::Max(0, NewLives);
	OnLivesChanged.Broadcast(CurrentLives);
}

// ========== Replication ==========

void AUWTowerDefenseGameMode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWTowerDefenseGameMode, CurrentWave);
	DOREPLIFETIME(AUWTowerDefenseGameMode, CurrentLives);
	DOREPLIFETIME(AUWTowerDefenseGameMode, CurrentGold);
	DOREPLIFETIME(AUWTowerDefenseGameMode, EnemiesAlive);
}

void AUWTowerDefenseGameMode::OnRep_CurrentLives()
{
	OnLivesChanged.Broadcast(CurrentLives);
}

void AUWTowerDefenseGameMode::OnRep_CurrentGold()
{
	OnGoldChanged.Broadcast(CurrentGold);
}
