// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "MassProcessor.h"
#include "MassEntityQuery.h"
#include "AI/Mass/UWMassNPCSpatialHash.h"
#include "UWMassNPCProcessors.generated.h"

/**
 * UUWMassLODProcessor — calculates distance to nearest player,
 * manages promotion/demotion timers for Ghost↔Mass↔Actor transitions.
 *
 * Runs every frame. Entities exceeding Actor promotion threshold
 * are flagged for UWNPCLayerBridge to handle.
 */
UCLASS()
class UWAI_API UUWMassLODProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UUWMassLODProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

private:
	FMassEntityQuery EntityQuery;

	/** Distance thresholds for layer transitions */
	float ActorPromotionDistance = 3000.0f;
	float MassDemotionDistance = 5000.0f;
	float PromotionTimeRequired = 0.5f;  // seconds entity must be in range before promotion
};

/**
 * UUWMassSteeringProcessor — applies steering forces to entity velocity.
 * Ground: NavMesh-projected waypoint following + obstacle avoidance.
 * Flying: full 3D steering behaviors.
 */
UCLASS()
class UWAI_API UUWMassSteeringProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UUWMassSteeringProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

private:
	FMassEntityQuery EntityQuery;
};

/**
 * UUWMassFlockProcessor — Boids flocking via spatial hash.
 * Calculates separation, alignment, cohesion forces for entities
 * with FUWMassFlockFragment. Rebuilds spatial hash each frame.
 */
UCLASS()
class UWAI_API UUWMassFlockProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UUWMassFlockProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

private:
	FMassEntityQuery EntityQuery;
	FUWMassNPCSpatialHash SpatialHash;

	float NeighborRadius = 800.0f;
	float SeparationRadius = 150.0f;
};

/**
 * UUWMassGroupProcessor — applies formation offsets from UWNPCGroupSubsystem.
 * Reads group handle from FUWMassGroupFragment, queries subsystem for
 * formation slot position, applies as steering target.
 */
UCLASS()
class UWAI_API UUWMassGroupProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UUWMassGroupProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

private:
	FMassEntityQuery EntityQuery;
};

/**
 * UUWMassCombatProcessor — simplified state machine for Mass-layer combat.
 * States: Idle → Alert → Combat → Fleeing.
 * No RPAI GOAP — just basic threat response until promoted to Actor layer.
 */
UCLASS()
class UWAI_API UUWMassCombatProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UUWMassCombatProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

private:
	FMassEntityQuery EntityQuery;

	float AlertRadius = 2000.0f;
	float CombatRadius = 1000.0f;
	float FleeHealthThreshold = 0.2f;  // flee below 20% HP
};

/**
 * UUWMassVisualsProcessor — updates ISM transforms from entity positions.
 * Integrates with MassRepresentation for instanced static mesh rendering.
 */
UCLASS()
class UWAI_API UUWMassVisualsProcessor : public UMassProcessor
{
	GENERATED_BODY()

public:
	UUWMassVisualsProcessor();

protected:
	virtual void ConfigureQueries(const TSharedRef<FMassEntityManager>& EntityManager) override;
	virtual void Execute(FMassEntityManager& EntityManager, FMassExecutionContext& Context) override;

private:
	FMassEntityQuery EntityQuery;
};
