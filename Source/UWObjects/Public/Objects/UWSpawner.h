// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWSpawner.generated.h"

UENUM(BlueprintType)
enum class EUWSpawnMode : uint8
{
	/** Spawn once when activated */
	Once,
	/** Spawn continuously at interval */
	Continuous,
	/** Spawn in waves */
	Wave,
	/** Spawn on trigger */
	Triggered,
	/** Respawn when spawned actor is destroyed */
	Respawn
};

USTRUCT(BlueprintType)
struct FUWSpawnEntry
{
	GENERATED_BODY()

	/** Actor class to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TSubclassOf<AActor> ActorClass;

	/** Spawn weight (for random selection) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.1"))
	float Weight = 1.0f;

	/** Override transform (relative to spawner) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FTransform RelativeTransform;

	/** If true, uses RelativeTransform */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bUseRelativeTransform = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWSpawnedDelegate, AUWSpawner*, Spawner, AActor*, SpawnedActor, int32, SpawnIndex);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWWaveDelegate, AUWSpawner*, Spawner, int32, WaveNumber);

/**
 * UWSpawner - Actor spawning primitive.
 * Supports various spawn modes, pools, random selection, and waves.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWSpawner : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWSpawner();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Spawn point marker */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> SpawnPoint;

	/** Visual marker (editor only) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class UBillboardComponent> SpawnMarker;

	// ========== Spawn Settings ==========

	/** Spawn mode */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Settings")
	EUWSpawnMode SpawnMode = EUWSpawnMode::Triggered;

	/** Actors to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Settings")
	TArray<FUWSpawnEntry> SpawnEntries;

	/** Spawn interval (for Continuous mode) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Settings", meta = (EditCondition = "SpawnMode == EUWSpawnMode::Continuous", ClampMin = "0.1"))
	float SpawnInterval = 5.0f;

	/** Maximum spawned actors alive at once (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Settings", meta = (ClampMin = "0"))
	int32 MaxAlive = 10;

	/** Total spawn limit (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Settings", meta = (ClampMin = "0"))
	int32 TotalSpawnLimit = 0;

	/** Respawn delay (for Respawn mode) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Settings", meta = (EditCondition = "SpawnMode == EUWSpawnMode::Respawn", ClampMin = "0.0"))
	float RespawnDelay = 3.0f;

	// ========== Wave Settings ==========

	/** Actors per wave */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Waves", meta = (EditCondition = "SpawnMode == EUWSpawnMode::Wave", ClampMin = "1"))
	int32 ActorsPerWave = 5;

	/** Delay between waves */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Waves", meta = (EditCondition = "SpawnMode == EUWSpawnMode::Wave", ClampMin = "0.0"))
	float WaveDelay = 10.0f;

	/** Total waves (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Waves", meta = (EditCondition = "SpawnMode == EUWSpawnMode::Wave", ClampMin = "0"))
	int32 TotalWaves = 0;

	/** If true, wave increases difficulty (more actors per wave) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Waves", meta = (EditCondition = "SpawnMode == EUWSpawnMode::Wave"))
	bool bScaleWaves = false;

	/** Actors added per wave when scaling */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Waves", meta = (EditCondition = "SpawnMode == EUWSpawnMode::Wave && bScaleWaves", ClampMin = "0"))
	int32 WaveScaleAmount = 1;

	// ========== Spawn Area ==========

	/** If true, spawns at random location within radius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Area")
	bool bRandomLocation = false;

	/** Random spawn radius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Area", meta = (EditCondition = "bRandomLocation", ClampMin = "0.0"))
	float SpawnRadius = 200.0f;

	/** If true, checks for collision before spawning */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Area")
	bool bCheckCollision = true;

	/** If true, adjusts spawn location to ground */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Spawner|Area")
	bool bSnapToGround = true;

	// ========== State ==========

	/** Get current alive spawned actors */
	UFUNCTION(BlueprintPure, Category = "UW Spawner|State")
	TArray<AActor*> GetSpawnedActors() const;

	/** Get alive count */
	UFUNCTION(BlueprintPure, Category = "UW Spawner|State")
	int32 GetAliveCount() const;

	/** Get total spawn count */
	UFUNCTION(BlueprintPure, Category = "UW Spawner|State")
	int32 GetTotalSpawnCount() const { return TotalSpawnCount; }

	/** Get current wave (for Wave mode) */
	UFUNCTION(BlueprintPure, Category = "UW Spawner|State")
	int32 GetCurrentWave() const { return CurrentWave; }

	// ========== Events ==========

	/** Called when actor is spawned */
	UPROPERTY(BlueprintAssignable, Category = "UW Spawner|Events")
	FUWSpawnedDelegate OnActorSpawned;

	/** Called when wave starts */
	UPROPERTY(BlueprintAssignable, Category = "UW Spawner|Events")
	FUWWaveDelegate OnWaveStarted;

	/** Called when wave is cleared */
	UPROPERTY(BlueprintAssignable, Category = "UW Spawner|Events")
	FUWWaveDelegate OnWaveCleared;

	// ========== Control ==========

	/** Spawn one actor */
	UFUNCTION(BlueprintCallable, Category = "UW Spawner|Control")
	AActor* SpawnOne();

	/** Spawn specific class */
	UFUNCTION(BlueprintCallable, Category = "UW Spawner|Control")
	AActor* SpawnClass(TSubclassOf<AActor> ActorClass);

	/** Start spawning (for Continuous/Wave modes) */
	UFUNCTION(BlueprintCallable, Category = "UW Spawner|Control")
	void StartSpawning();

	/** Stop spawning */
	UFUNCTION(BlueprintCallable, Category = "UW Spawner|Control")
	void StopSpawning();

	/** Destroy all spawned actors */
	UFUNCTION(BlueprintCallable, Category = "UW Spawner|Control")
	void DestroyAllSpawned();

	/** Start next wave (for Wave mode) */
	UFUNCTION(BlueprintCallable, Category = "UW Spawner|Control")
	void StartNextWave();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event for spawn */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Spawner|Events", meta = (DisplayName = "On Actor Spawned"))
	void K2_OnActorSpawned(AActor* SpawnedActor);

	/** Configure spawned actor (Blueprint override) */
	UFUNCTION(BlueprintNativeEvent, Category = "UW Spawner|Events", meta = (DisplayName = "Configure Spawned Actor"))
	void ConfigureSpawnedActor(AActor* SpawnedActor);

	/** Handle activation */
	virtual void Activate() override;

	/** Handle incoming signals for spawner control */
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

private:
	/** Currently spawned actors */
	TArray<TWeakObjectPtr<AActor>> SpawnedActors;

	/** Total spawn count */
	int32 TotalSpawnCount = 0;

	/** Current wave number */
	int32 CurrentWave = 0;

	/** Actors spawned in current wave */
	int32 WaveSpawnCount = 0;

	/** Time since last spawn */
	float SpawnTimer = 0.0f;

	/** Is actively spawning */
	bool bIsSpawning = false;

	/** Is waiting for wave */
	bool bWaitingForWave = false;

	/** Wave timer */
	float WaveTimer = 0.0f;

	/** Select random spawn entry based on weights */
	const FUWSpawnEntry* SelectRandomEntry() const;

	/** Get spawn transform */
	FTransform GetSpawnTransform(const FUWSpawnEntry* Entry) const;

	/** Find valid spawn location */
	bool FindValidSpawnLocation(FVector& OutLocation) const;

	/** Handle spawned actor destroyed */
	UFUNCTION()
	void OnSpawnedActorDestroyed(AActor* DestroyedActor);

	/** Clean up invalid references */
	void CleanupSpawnedActors();

	/** Check if can spawn more */
	bool CanSpawn() const;
};
