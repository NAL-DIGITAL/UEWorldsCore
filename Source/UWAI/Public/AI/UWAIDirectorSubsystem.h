// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWNPCTypes.h"
#include "UWAIDirectorSubsystem.generated.h"

class UUWSpawnWaveConfig;
class UUWAINPCData;
class AUWDirectorZone;
class UCurveFloat;

/**
 * Spawn request queued by the Director for deferred processing.
 */
USTRUCT()
struct FUWSpawnRequest
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const UUWAINPCData> Archetype = nullptr;

	UPROPERTY()
	FVector Location = FVector::ZeroVector;

	UPROPERTY()
	float Priority = 1.0f;

	UPROPERTY()
	EUWGroupStrategy GroupStrategy = EUWGroupStrategy::Solitary;
};

/**
 * Difficulty modifier set — multipliers applied to NPC stats based on difficulty level.
 */
USTRUCT(BlueprintType)
struct FUWDifficultyModifiers
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty")
	float HealthMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty")
	float DamageMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty")
	float AggressionMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty")
	float ReactionTimeMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Difficulty")
	float GroupSizeMultiplier = 1.0f;
};

/**
 * UWAIDirectorSubsystem — L4D-style AI Director for pacing and encounter management.
 *
 * Responsibilities:
 * - Intensity tracking (0-1): player stress estimation from HP, damage, kills, enemy count
 * - Wave management: spawn budget, wave templates, directional spawning
 * - Difficulty scaling: 5 levels (0=Easy to 4=Nightmare) + adaptive ±0.01/min
 * - Population management: per-layer caps (500 Ghost / 150 Mass / 25 Actor)
 *
 * Per-zone configuration via AUWDirectorZone volumes.
 * Server-authoritative.
 */
UCLASS()
class UWAI_API UUWAIDirectorSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	// ─── Wave Spawning ───────────────────────────────────────────────

	/** Spawn a full wave at a given center location */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Director")
	void SpawnWave(const UUWSpawnWaveConfig* WaveConfig, const FVector& SpawnCenter);

	/** Queue a single NPC spawn request */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Director")
	void RequestSpawn(const UUWAINPCData* Archetype, const FVector& Location, float Priority);

	// ─── Intensity ───────────────────────────────────────────────────

	UFUNCTION(BlueprintPure, Category = "UW|AI|Director")
	float GetCurrentIntensity() const { return CurrentIntensity; }

	UFUNCTION(BlueprintPure, Category = "UW|AI|Director")
	float GetDesiredIntensity() const { return DesiredIntensity; }

	// ─── Difficulty ──────────────────────────────────────────────────

	UFUNCTION(BlueprintPure, Category = "UW|AI|Director")
	int32 GetDifficultyLevel() const { return DifficultyLevel; }

	UFUNCTION(BlueprintCallable, Category = "UW|AI|Director")
	void SetDifficultyLevel(int32 NewLevel);

	UFUNCTION(BlueprintPure, Category = "UW|AI|Director")
	FUWDifficultyModifiers GetCurrentModifiers() const { return CurrentModifiers; }

	// ─── Population ──────────────────────────────────────────────────

	UFUNCTION(BlueprintPure, Category = "UW|AI|Director")
	int32 GetActiveNPCCount() const { return ActiveActorCount; }

	// ─── Zone ────────────────────────────────────────────────────────

	/** Register a Director Zone volume */
	void RegisterZone(AUWDirectorZone* Zone);
	void UnregisterZone(AUWDirectorZone* Zone);

	// ─── Config ──────────────────────────────────────────────────────

	/** Enable/disable adaptive difficulty adjustment */
	UPROPERTY(EditAnywhere, Category = "UW|AI|Director")
	bool bAdaptiveDifficulty = true;

	/** Maximum NPC actors in the world */
	UPROPERTY(EditAnywhere, Category = "UW|AI|Director")
	int32 MaxActorPopulation = 25;

	/** Spawn budget — deducted when waves are spawned, regenerates over time */
	UPROPERTY(EditAnywhere, Category = "UW|AI|Director")
	float SpawnBudget = 100.0f;

	/** Budget regeneration rate (points per second) */
	UPROPERTY(EditAnywhere, Category = "UW|AI|Director")
	float BudgetRegenRate = 2.0f;

private:
	void UpdateIntensity(float DeltaTime);
	void EvaluateSpawnDirective();
	void ProcessSpawnQueue();
	void UpdateAdaptiveDifficulty(float DeltaTime);
	float CalculatePlayerStress() const;
	void RecalculateModifiers();

	// ─── State ───────────────────────────────────────────────────────

	float CurrentIntensity = 0.0f;
	float DesiredIntensity = 0.3f;
	float IntensityDecayRate = 0.05f;
	float CurrentBudget = 100.0f;

	int32 DifficultyLevel = 2; // Normal
	float AdaptiveDifficultyAccum = 0.0f;
	FUWDifficultyModifiers CurrentModifiers;

	int32 ActiveActorCount = 0;

	TArray<FUWSpawnRequest> SpawnQueue;

	UPROPERTY()
	TArray<TWeakObjectPtr<AUWDirectorZone>> ActiveZones;

	/** Wave cooldowns: WaveConfig → time remaining */
	TMap<const UUWSpawnWaveConfig*, float> WaveCooldowns;

	/** Per-difficulty modifier tables */
	static const FUWDifficultyModifiers DifficultyTable[5];
};
