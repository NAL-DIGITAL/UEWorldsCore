// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAIDirectorSubsystem.h"
#include "AI/UWSpawnWaveConfig.h"
#include "AI/UWAINPCData.h"
#include "AI/UWDirectorZone.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/PlayerController.h"

DECLARE_STATS_GROUP(TEXT("UWAIDirector"), STATGROUP_UWAIDirector, STATCAT_Advanced);
DECLARE_CYCLE_STAT(TEXT("UWAIDirector::Tick"), STAT_UWAIDirectorTick, STATGROUP_UWAIDirector);

// Difficulty table: Easy(0), Normal(1), Hard(2), Veteran(3), Nightmare(4)
const FUWDifficultyModifiers UUWAIDirectorSubsystem::DifficultyTable[5] = {
	{ 0.7f, 0.7f, 0.5f, 1.5f, 0.6f },  // Easy
	{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f },  // Normal
	{ 1.3f, 1.2f, 1.3f, 0.8f, 1.2f },  // Hard
	{ 1.6f, 1.5f, 1.6f, 0.6f, 1.5f },  // Veteran
	{ 2.0f, 2.0f, 2.0f, 0.4f, 2.0f },  // Nightmare
};

void UUWAIDirectorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	CurrentBudget = SpawnBudget;
	RecalculateModifiers();
}

void UUWAIDirectorSubsystem::Deinitialize()
{
	SpawnQueue.Empty();
	ActiveZones.Empty();
	WaveCooldowns.Empty();
	Super::Deinitialize();
}

void UUWAIDirectorSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWAIDirectorTick);

	// Regenerate spawn budget
	CurrentBudget = FMath::Min(CurrentBudget + BudgetRegenRate * DeltaTime, SpawnBudget);

	// Tick wave cooldowns
	TArray<const UUWSpawnWaveConfig*> ExpiredCooldowns;
	for (auto& Pair : WaveCooldowns)
	{
		Pair.Value -= DeltaTime;
		if (Pair.Value <= 0.0f)
		{
			ExpiredCooldowns.Add(Pair.Key);
		}
	}
	for (const auto* Key : ExpiredCooldowns)
	{
		WaveCooldowns.Remove(Key);
	}

	UpdateIntensity(DeltaTime);
	EvaluateSpawnDirective();
	ProcessSpawnQueue();

	if (bAdaptiveDifficulty)
	{
		UpdateAdaptiveDifficulty(DeltaTime);
	}
}

TStatId UUWAIDirectorSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWAIDirectorSubsystem, STATGROUP_UWAIDirector);
}

bool UUWAIDirectorSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UUWAIDirectorSubsystem::SpawnWave(const UUWSpawnWaveConfig* WaveConfig, const FVector& SpawnCenter)
{
	if (!WaveConfig)
	{
		return;
	}

	// Check difficulty requirement
	if (WaveConfig->MinDifficulty > DifficultyLevel)
	{
		return;
	}

	// Check cooldown
	if (WaveCooldowns.Contains(WaveConfig))
	{
		return;
	}

	// Check budget
	if (CurrentBudget < WaveConfig->BudgetCost)
	{
		return;
	}

	CurrentBudget -= WaveConfig->BudgetCost;
	CurrentIntensity = FMath::Min(CurrentIntensity + WaveConfig->IntensityContribution, 1.0f);

	// Set cooldown
	if (WaveConfig->Cooldown > 0.0f)
	{
		WaveCooldowns.Add(WaveConfig, WaveConfig->Cooldown);
	}

	// Queue spawn requests for each entry
	for (const FUWWaveEntry& Entry : WaveConfig->Composition)
	{
		if (!Entry.Archetype)
		{
			continue;
		}

		for (int32 i = 0; i < Entry.Count; ++i)
		{
			FUWSpawnRequest Request;
			Request.Archetype = Entry.Archetype;
			Request.Location = SpawnCenter + FVector(
				FMath::RandRange(-300.0f, 300.0f),
				FMath::RandRange(-300.0f, 300.0f),
				0.0f);
			Request.Priority = 1.0f;
			Request.GroupStrategy = Entry.GroupStrategy;
			SpawnQueue.Add(Request);
		}
	}
}

void UUWAIDirectorSubsystem::RequestSpawn(const UUWAINPCData* Archetype, const FVector& Location, float Priority)
{
	FUWSpawnRequest Request;
	Request.Archetype = Archetype;
	Request.Location = Location;
	Request.Priority = Priority;
	SpawnQueue.Add(Request);
}

void UUWAIDirectorSubsystem::SetDifficultyLevel(int32 NewLevel)
{
	DifficultyLevel = FMath::Clamp(NewLevel, 0, 4);
	RecalculateModifiers();
}

void UUWAIDirectorSubsystem::RegisterZone(AUWDirectorZone* Zone)
{
	if (Zone)
	{
		ActiveZones.AddUnique(Zone);
	}
}

void UUWAIDirectorSubsystem::UnregisterZone(AUWDirectorZone* Zone)
{
	ActiveZones.Remove(Zone);
}

void UUWAIDirectorSubsystem::UpdateIntensity(float DeltaTime)
{
	const float PlayerStress = CalculatePlayerStress();

	// Blend current intensity toward player stress, with decay
	const float StressWeight = 0.3f;
	const float TargetIntensity = FMath::Clamp(PlayerStress, 0.0f, 1.0f);

	CurrentIntensity = FMath::FInterpTo(CurrentIntensity, TargetIntensity, DeltaTime, IntensityDecayRate * 10.0f);

	// Get desired intensity from zone curve if available
	DesiredIntensity = 0.3f; // default baseline
	for (const auto& ZonePtr : ActiveZones)
	{
		if (ZonePtr.IsValid() && ZonePtr->IntensityCurve)
		{
			const float GameTime = GetWorld()->GetTimeSeconds();
			DesiredIntensity = ZonePtr->IntensityCurve->GetFloatValue(GameTime);
			break; // Use first active zone's curve
		}
	}
}

void UUWAIDirectorSubsystem::EvaluateSpawnDirective()
{
	constexpr float IntensityThreshold = 0.2f;

	// If current intensity is significantly below desired, spawn more
	if (CurrentIntensity < DesiredIntensity - IntensityThreshold && CurrentBudget > 5.0f)
	{
		// Find a suitable wave from active zones
		for (const auto& ZonePtr : ActiveZones)
		{
			if (!ZonePtr.IsValid())
			{
				continue;
			}

			for (const auto& WaveConfig : ZonePtr->WaveTemplates)
			{
				if (WaveConfig && !WaveCooldowns.Contains(WaveConfig)
					&& WaveConfig->MinDifficulty <= DifficultyLevel
					&& WaveConfig->BudgetCost <= CurrentBudget)
				{
					SpawnWave(WaveConfig, ZonePtr->GetActorLocation());
					return; // One wave per tick
				}
			}
		}
	}
}

void UUWAIDirectorSubsystem::ProcessSpawnQueue()
{
	// Sort by priority (highest first)
	SpawnQueue.Sort([](const FUWSpawnRequest& A, const FUWSpawnRequest& B)
	{
		return A.Priority > B.Priority;
	});

	int32 SpawnsThisTick = 0;
	constexpr int32 MaxSpawnsPerTick = 5;

	for (int32 i = SpawnQueue.Num() - 1; i >= 0; --i)
	{
		if (SpawnsThisTick >= MaxSpawnsPerTick || ActiveActorCount >= MaxActorPopulation)
		{
			break;
		}

		// The actual spawning is deferred to the game mode or spawner system.
		// For now, we just track that the request was processed.
		// Full integration with UWSpawner happens in Task 11.
		ActiveActorCount++;
		SpawnsThisTick++;
		SpawnQueue.RemoveAt(i);
	}
}

void UUWAIDirectorSubsystem::UpdateAdaptiveDifficulty(float DeltaTime)
{
	// Slowly drift difficulty based on player performance
	const float PlayerStress = CalculatePlayerStress();

	// If player is doing too well (low stress), increase difficulty slightly
	// If player is struggling (high stress), decrease difficulty slightly
	const float AdjustRate = 0.01f; // ±0.01 per minute = very slow

	if (PlayerStress < 0.2f)
	{
		AdaptiveDifficultyAccum += AdjustRate * DeltaTime / 60.0f;
	}
	else if (PlayerStress > 0.7f)
	{
		AdaptiveDifficultyAccum -= AdjustRate * DeltaTime / 60.0f;
	}

	// Apply accumulated adjustment (only at thresholds of ±1.0)
	if (AdaptiveDifficultyAccum >= 1.0f && DifficultyLevel < 4)
	{
		DifficultyLevel++;
		AdaptiveDifficultyAccum = 0.0f;
		RecalculateModifiers();
	}
	else if (AdaptiveDifficultyAccum <= -1.0f && DifficultyLevel > 0)
	{
		DifficultyLevel--;
		AdaptiveDifficultyAccum = 0.0f;
		RecalculateModifiers();
	}
}

float UUWAIDirectorSubsystem::CalculatePlayerStress() const
{
	// Estimate player stress from game state:
	// - More active enemies = more stress
	// - Recent damage taken = more stress
	// - Low health = more stress
	//
	// Returns 0-1 where 0 = relaxed, 1 = max stress

	const float EnemyStress = FMath::Clamp(
		static_cast<float>(ActiveActorCount) / FMath::Max(static_cast<float>(MaxActorPopulation), 1.0f),
		0.0f, 1.0f);

	return EnemyStress * 0.6f + CurrentIntensity * 0.4f;
}

void UUWAIDirectorSubsystem::RecalculateModifiers()
{
	const int32 ClampedLevel = FMath::Clamp(DifficultyLevel, 0, 4);
	CurrentModifiers = DifficultyTable[ClampedLevel];
}
