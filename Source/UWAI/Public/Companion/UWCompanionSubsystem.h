// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameFramework/OnlineReplStructs.h"
#include "Companion/UWCompanionTypes.h"
#include "UWCompanionSubsystem.generated.h"

class UUWCompanionComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCompanionSpawnedDelegate, AActor*, Companion, const FUniqueNetIdRepl&, OwnerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCompanionDespawnedDelegate, AActor*, Companion, const FUniqueNetIdRepl&, OwnerID);

/**
 * UWCompanionSubsystem — World subsystem that manages companion definitions,
 * spawning, and per-player companion tracking.
 *
 * Maintains a registry of companion definitions (templates) and tracks all
 * active companions in the world. Enforces a per-player companion limit.
 *
 * Usage:
 *  1. Register definitions with RegisterDefinition() at startup or from data assets
 *  2. Spawn companions with SpawnCompanion() — returns the spawned actor
 *  3. Query with GetPlayerCompanions() / GetCompanionCount()
 *  4. Despawn with DespawnCompanion()
 */
UCLASS()
class UWAI_API UUWCompanionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ===== Configuration =====

	/** Maximum companions a single player can have active simultaneously */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Companion|Config", meta = (ClampMin = "1"))
	int32 MaxCompanionsPerPlayer = 3;

	// ===== Definition Registry =====

	/**
	 * Register a companion definition template.
	 * Must be called before SpawnCompanion for that CompanionID.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Registry")
	void RegisterDefinition(const FUWCompanionDefinition& Definition);

	/**
	 * Get a registered definition by CompanionID.
	 * Returns null if not found.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Registry")
	bool GetDefinition(FName CompanionID, FUWCompanionDefinition& OutDefinition) const;

	/** Get all registered definitions */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Registry")
	TArray<FUWCompanionDefinition> GetAllDefinitions() const;

	// ===== Spawning =====

	/**
	 * Spawn a companion from a registered definition.
	 * Creates the actor, attaches UWCompanionComponent (if not already present),
	 * initializes stats from the definition, and assigns ownership.
	 *
	 * @param CompanionID - Must match a registered definition
	 * @param Location - World location to spawn at
	 * @param OwnerID - Player who owns this companion
	 * @return The spawned companion actor, or null on failure
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Spawning")
	AActor* SpawnCompanion(FName CompanionID, FVector Location, const FUniqueNetIdRepl& OwnerID);

	/**
	 * Despawn a companion actor and remove it from tracking.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Spawning")
	void DespawnCompanion(AActor* CompanionActor);

	// ===== Queries =====

	/** Get all active companions owned by a player */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Query")
	TArray<AActor*> GetPlayerCompanions(const FUniqueNetIdRepl& OwnerID) const;

	/** Get the number of active companions for a player */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Query")
	int32 GetCompanionCount(const FUniqueNetIdRepl& OwnerID) const;

	/** Get all active companions in the world */
	UFUNCTION(BlueprintCallable, Category = "UW Companion|Query")
	TArray<AActor*> GetAllActiveCompanions() const;

	/** Check if a player can spawn another companion (under the limit) */
	UFUNCTION(BlueprintPure, Category = "UW Companion|Query")
	bool CanPlayerSpawnCompanion(const FUniqueNetIdRepl& OwnerID) const;

	// ===== Delegates =====

	UPROPERTY(BlueprintAssignable, Category = "UW Companion|Events")
	FUWCompanionSpawnedDelegate OnCompanionSpawned;

	UPROPERTY(BlueprintAssignable, Category = "UW Companion|Events")
	FUWCompanionDespawnedDelegate OnCompanionDespawned;

protected:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	/** Registered companion definitions (CompanionID → Definition) */
	TMap<FName, FUWCompanionDefinition> CompanionDatabase;

	/** Active companions per player (OwnerID → list of companion actors) */
	TMap<FUniqueNetIdRepl, TArray<TWeakObjectPtr<AActor>>> ActiveCompanions;

	/** Periodic cleanup of destroyed companion actors from the tracking maps */
	void CleanupDestroyedCompanions();

	FTimerHandle CleanupTimerHandle;
};
