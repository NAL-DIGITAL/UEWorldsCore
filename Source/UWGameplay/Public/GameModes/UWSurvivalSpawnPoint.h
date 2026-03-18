// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWSurvivalSpawnPoint.generated.h"

class USphereComponent;
class UBillboardComponent;

/**
 * UWSurvivalSpawnPoint - Configurable spawn location for survival mode enemies.
 * Supports type tags (ground, air, boss), activation radius, and weighted random selection.
 */
UCLASS()
class UWGAMEPLAY_API AUWSurvivalSpawnPoint : public AActor
{
	GENERATED_BODY()

public:
	AUWSurvivalSpawnPoint();

	// ========== Configuration ==========

	/** Tags defining what type of enemies can spawn here (e.g. UW.Enemy.Ground, UW.Enemy.Boss) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival|Spawn")
	FGameplayTagContainer SpawnTypeTags;

	/** Spawn weight — higher values make this point more likely to be selected */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival|Spawn", meta = (ClampMin = "0.1"))
	float SpawnWeight = 1.0f;

	/** Activation radius — enemies only spawn here when a player is within this distance.
	 *  0 = always active (no distance check). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival|Spawn", meta = (ClampMin = "0.0"))
	float ActivationRadius = 5000.0f;

	/** Maximum number of enemies that can be alive from this spawn point at once (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival|Spawn", meta = (ClampMin = "0"))
	int32 MaxConcurrentSpawns = 0;

	/** Whether this spawn point is enabled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Survival|Spawn")
	bool bEnabled = true;

	// ========== Runtime Queries ==========

	/** Is this spawn point currently available for spawning? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival|Spawn")
	bool IsAvailableForSpawn() const;

	/** Does this spawn point match the given enemy type tag? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival|Spawn")
	bool MatchesEnemyType(const FGameplayTag& EnemyTypeTag) const;

	/** Is a player within activation radius? */
	UFUNCTION(BlueprintPure, Category = "UW|Survival|Spawn")
	bool IsPlayerInRange() const;

	/** Get the spawn transform (location + rotation) */
	UFUNCTION(BlueprintPure, Category = "UW|Survival|Spawn")
	FTransform GetSpawnTransform() const;

	/** Get current number of alive enemies spawned from this point */
	UFUNCTION(BlueprintPure, Category = "UW|Survival|Spawn")
	int32 GetCurrentSpawnCount() const { return CurrentSpawnCount; }

	// ========== Server Tracking ==========

	/** Notify that an enemy was spawned from this point */
	void NotifyEnemySpawned();

	/** Notify that an enemy from this point was killed */
	void NotifyEnemyKilled();

	/** Reset spawn tracking (call between waves) */
	void ResetSpawnTracking();

protected:
	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Survival|Spawn")
	TObjectPtr<USceneComponent> SceneRoot;

#if WITH_EDITORONLY_DATA
	/** Billboard for editor visualization */
	UPROPERTY(VisibleAnywhere, Category = "UW|Survival|Spawn")
	TObjectPtr<UBillboardComponent> EditorBillboard;

	/** Sphere showing activation radius in editor */
	UPROPERTY(VisibleAnywhere, Category = "UW|Survival|Spawn")
	TObjectPtr<USphereComponent> ActivationRadiusVisual;
#endif

private:
	/** Number of currently alive enemies spawned from this point */
	int32 CurrentSpawnCount = 0;
};
