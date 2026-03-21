// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "UWProjectileSubsystem.generated.h"

// ============================================================================
// FUWProjectileInstance — Data-oriented projectile representation.
// No actor, no component — just a struct ticked by the subsystem.
// Inherits FFastArraySerializerItem for efficient network delta replication
// when embedded in a replicated container (e.g., on GameState).
// ============================================================================

USTRUCT(BlueprintType)
struct UWCOMBAT_API FUWProjectileInstance : public FFastArraySerializerItem
{
	GENERATED_BODY()

	/** Unique identifier for this projectile instance. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combat|Projectile")
	int32 ProjectileID = INDEX_NONE;

	/** Current world-space position. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combat|Projectile")
	FVector Position = FVector::ZeroVector;

	/** Current velocity (direction * speed) in cm/s. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combat|Projectile")
	FVector Velocity = FVector::ZeroVector;

	/** Seconds remaining before auto-expire. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combat|Projectile")
	float LifeRemaining = 5.0f;

	/** Collision sphere radius in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Projectile", meta = (ClampMin = "1.0"))
	float Radius = 10.0f;

	/** Damage dealt on hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Projectile", meta = (ClampMin = "0.0"))
	float Damage = 25.0f;

	/** Gameplay tag identifying the damage type (e.g. UW.Damage.Physical). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Projectile")
	FGameplayTag DamageType;

	/** Weak reference to the actor that spawned this projectile. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combat|Projectile")
	TWeakObjectPtr<AActor> Instigator;

	/** Marked true when the projectile should be removed at the end of the tick. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Combat|Projectile")
	bool bPendingDestroy = false;
};

// ============================================================================
// FUWProjectileArray — FFastArraySerializer wrapper for network delta replication.
// Embed this on a replicated actor (e.g., AGameStateBase subclass) and call
// MarkItemDirty / MarkArrayDirty to push deltas to clients.
// The subsystem itself does NOT replicate — it only simulates.
// ============================================================================

USTRUCT(BlueprintType)
struct UWCOMBAT_API FUWProjectileArray : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW Combat|Projectile")
	TArray<FUWProjectileInstance> Items;

	// --- FFastArraySerializer contract ---

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FUWProjectileInstance, FUWProjectileArray>(Items, DeltaParms, *this);
	}
};

template<>
struct TStructOpsTypeTraits<FUWProjectileArray> : public TStructOpsTypeTraitsBase2<FUWProjectileArray>
{
	enum
	{
		WithNetDeltaSerializer = true,
	};
};

// ============================================================================
// Delegate fired when a data-oriented projectile hits something.
// ============================================================================

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(
	FUWOnDataProjectileHit,
	int32, ProjectileID,
	AActor*, HitActor,
	const FHitResult&, HitResult);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FUWOnDataProjectileDestroyed,
	int32, ProjectileID);

// ============================================================================
// UUWProjectileSubsystem — Actorless projectile simulation.
//
// Pattern from ActionRoguelike's RogueProjectilesSubsystem.
// All projectiles are flat structs ticked in a single pass —
// no per-actor overhead, cache-friendly iteration, trivially profilable.
//
// Responsibilities:
//   - Spawn / destroy projectile instances
//   - Simulate movement (position += velocity * dt)
//   - Sphere-sweep collision detection
//   - Apply damage on hit via UGameplayStatics::ApplyPointDamage
//     and IUWDamageable when available
//   - Expire projectiles whose lifetime has elapsed
//
// Replication is NOT handled here. A GameState component should own
// an FUWProjectileArray, copy data from the subsystem, and replicate via
// FFastArraySerializer deltas.
// ============================================================================

UCLASS()
class UWCOMBAT_API UUWProjectileSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// --- Spawning ---

	/**
	 * Spawn a new data-oriented projectile.
	 *
	 * @param Origin       World-space spawn location.
	 * @param Direction    Launch direction (will be normalised internally).
	 * @param Speed        Travel speed in cm/s.
	 * @param Damage       Damage on hit.
	 * @param Radius       Collision sphere radius in cm.
	 * @param LifeSpan     Seconds before auto-expire.
	 * @param DamageType   Gameplay tag for damage classification.
	 * @param Instigator   Actor responsible for this projectile.
	 * @return Unique ProjectileID (always > 0).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Projectile Subsystem")
	int32 SpawnProjectile(
		FVector Origin,
		FVector Direction,
		float Speed,
		float Damage,
		float Radius,
		float LifeSpan,
		FGameplayTag DamageType,
		AActor* Instigator);

	/** Mark a projectile for removal by ID. Safe to call during tick. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Projectile Subsystem")
	void DestroyProjectile(int32 ProjectileID);

	/** Number of currently alive projectiles. */
	UFUNCTION(BlueprintPure, Category = "UW Combat|Projectile Subsystem")
	int32 GetProjectileCount() const;

	/** Read-only access to the active projectile array (for replication snapshots, debug draw, etc.). */
	UFUNCTION(BlueprintPure, Category = "UW Combat|Projectile Subsystem")
	const TArray<FUWProjectileInstance>& GetProjectiles() const { return Projectiles; }

	// --- Events ---

	/** Fired when any data-oriented projectile hits an actor. */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnDataProjectileHit OnProjectileHit;

	/** Fired when a projectile is removed (hit, expired, or manual destroy). */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnDataProjectileDestroyed OnProjectileDestroyed;

	// --- Configuration ---

	/** Collision channel used for sphere sweeps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Projectile Subsystem")
	TEnumAsByte<ECollisionChannel> CollisionChannel = ECC_WorldDynamic;

	// --- UTickableWorldSubsystem interface ---
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickableInEditor() const override { return false; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** All active projectile instances. */
	TArray<FUWProjectileInstance> Projectiles;

	/** Monotonically increasing ID counter. Starts at 1. */
	int32 NextProjectileID = 1;

	/** Simulate movement and decrement lifetime. */
	void SimulateProjectiles(float DeltaTime);

	/** Perform sphere sweeps for all active projectiles. */
	void ProcessCollisions(float DeltaTime);

	/** Apply damage to the hit actor, preferring IUWDamageable. */
	void ApplyHitDamage(const FUWProjectileInstance& Projectile, AActor* HitActor, const FHitResult& HitResult);

	/** Remove all projectiles flagged bPendingDestroy and broadcast events. */
	void CleanupDestroyedProjectiles();
};
