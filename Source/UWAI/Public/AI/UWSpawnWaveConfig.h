// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UWNPCTypes.h"
#include "UWSpawnWaveConfig.generated.h"

/**
 * UWSpawnWaveConfig — defines composition and behavior of a spawn wave.
 *
 * Used by UWAIDirectorSubsystem to spawn groups of NPCs with specific archetypes,
 * timing, and formation. Also used by UWBossPhaseConfig for phase-triggered spawns.
 */
UCLASS(BlueprintType)
class UWAI_API UUWSpawnWaveConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/** Human-readable wave name (e.g., "Scout Pack", "Heavy Assault") */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	FName WaveName;

	/** Budget cost deducted from Director's SpawnBudget when this wave is used */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave", meta = (ClampMin = "0.0"))
	float BudgetCost = 10.0f;

	/** Archetype + count + delay entries making up this wave */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	TArray<FUWWaveEntry> Composition;

	/** How spawned NPCs are placed in the world */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave")
	EUWSpawnMethod SpawnMethod = EUWSpawnMethod::SpawnPoints;

	/** How much this wave contributes to the Director's current intensity (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float IntensityContribution = 0.3f;

	/** Minimum difficulty level required to use this wave (0=Easy, 4=Nightmare) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave", meta = (ClampMin = "0", ClampMax = "4"))
	int32 MinDifficulty = 0;

	/** Seconds before this wave template can be reused by the Director */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wave", meta = (ClampMin = "0.0"))
	float Cooldown = 30.0f;
};
