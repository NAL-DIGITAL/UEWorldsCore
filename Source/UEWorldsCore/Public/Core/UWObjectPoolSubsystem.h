// Copyright NALWorlds Team. All Rights Reserved.
#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/Interface.h"
#include "UWObjectPoolSubsystem.generated.h"

/**
 * Interface for actors that participate in object pooling.
 * Provides lifecycle hooks for acquire/return operations.
 * Inspired by ActionRoguelike's IRogueActorPoolingInterface.
 */
UINTERFACE(MinimalAPI, BlueprintType)
class UUWPoolable : public UInterface
{
	GENERATED_BODY()
};

class UEWORLDSCORE_API IUWPoolable
{
	GENERATED_BODY()
public:
	/** Called when the actor is acquired from the pool (instead of BeginPlay) */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Pool")
	void OnPoolAcquired();

	/** Called when the actor is returned to the pool (instead of EndPlay) */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Pool")
	void OnPoolReturned();

	/** Called during prewarm to set up default state */
	UFUNCTION(BlueprintNativeEvent, Category = "UW|Pool")
	void OnPoolPrewarm();
};

/**
 * Object pool subsystem — manages reusable actor pools.
 * Reduces spawn/destroy overhead for frequently used actors (projectiles, pickups, VFX).
 *
 * Features (enhanced from ActionRoguelike patterns):
 * - IUWPoolable interface for lifecycle hooks
 * - CVar toggle (uw.ObjectPooling)
 * - Static convenience functions for easy access
 * - Pool statistics for debugging
 */
UCLASS()
class UEWORLDSCORE_API UUWObjectPoolSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()
public:
	// --- Core API ---

	/** Acquire an actor from the pool, or spawn a new one if pool is empty */
	UFUNCTION(BlueprintCallable, Category = "UW|Pool", meta = (WorldContext = "WorldContextObject"))
	AActor* AcquireFromPool(TSubclassOf<AActor> ActorClass, const FTransform& Transform);

	/** Return an actor to the pool for reuse */
	UFUNCTION(BlueprintCallable, Category = "UW|Pool")
	void ReturnToPool(AActor* Actor);

	/** Pre-spawn actors into the pool for later use */
	UFUNCTION(BlueprintCallable, Category = "UW|Pool")
	void PrewarmPool(TSubclassOf<AActor> ActorClass, int32 Count);

	/** Get available actors in pool for a class */
	UFUNCTION(BlueprintPure, Category = "UW|Pool")
	int32 GetPoolSize(TSubclassOf<AActor> ActorClass) const;

	// --- Static Convenience ---

	/** Static helper: Acquire from pool (finds subsystem automatically) */
	UFUNCTION(BlueprintCallable, Category = "UW|Pool", meta = (WorldContext = "WorldContextObject"))
	static AActor* SpawnPooled(const UObject* WorldContextObject, TSubclassOf<AActor> ActorClass, const FTransform& Transform);

	/** Static helper: Return to pool (finds subsystem automatically) */
	UFUNCTION(BlueprintCallable, Category = "UW|Pool", meta = (WorldContext = "WorldContextObject"))
	static void ReleaseToPool(const UObject* WorldContextObject, AActor* Actor);

	// --- Stats ---

	/** Get total actors across all pools */
	UFUNCTION(BlueprintPure, Category = "UW|Pool")
	int32 GetTotalPooledActors() const;

	/** Get number of classes with active pools */
	UFUNCTION(BlueprintPure, Category = "UW|Pool")
	int32 GetActivePoolCount() const;

	/** Is pooling enabled (checks CVar) */
	UFUNCTION(BlueprintPure, Category = "UW|Pool")
	static bool IsPoolingEnabled();

	virtual void Deinitialize() override;

protected:
	TMap<TObjectPtr<UClass>, TArray<TWeakObjectPtr<AActor>>> PooledActors;

	/** Track total acquires/returns for stats */
	int32 TotalAcquires = 0;
	int32 TotalReturns = 0;
	int32 TotalPoolMisses = 0;
};
