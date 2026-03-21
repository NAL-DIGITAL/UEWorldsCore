// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWProjectileSubsystem.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Core/UWGameplayTags.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

DECLARE_CYCLE_STAT(TEXT("UWProjectileSubsystem Tick"), STAT_UWProjectileSubsystem, STATGROUP_Game);
DECLARE_CYCLE_STAT(TEXT("UWProjectile Simulate"), STAT_UWProjectileSimulate, STATGROUP_Game);
DECLARE_CYCLE_STAT(TEXT("UWProjectile Collisions"), STAT_UWProjectileCollisions, STATGROUP_Game);
DECLARE_CYCLE_STAT(TEXT("UWProjectile Cleanup"), STAT_UWProjectileCleanup, STATGROUP_Game);

// ============================================================================
// Spawning / Destroying
// ============================================================================

int32 UUWProjectileSubsystem::SpawnProjectile(
	FVector Origin,
	FVector Direction,
	float Speed,
	float Damage,
	float Radius,
	float LifeSpan,
	FGameplayTag DamageType,
	AActor* Instigator)
{
	FUWProjectileInstance& NewProjectile = Projectiles.AddDefaulted_GetRef();

	NewProjectile.ProjectileID = NextProjectileID++;
	NewProjectile.Position     = Origin;
	NewProjectile.Velocity     = Direction.GetSafeNormal() * Speed;
	NewProjectile.Damage       = FMath::Max(0.0f, Damage);
	NewProjectile.Radius       = FMath::Max(1.0f, Radius);
	NewProjectile.LifeRemaining = FMath::Max(0.0f, LifeSpan);
	NewProjectile.DamageType   = DamageType.IsValid() ? DamageType : UWTags::Damage_Physical.GetTag();
	NewProjectile.Instigator   = Instigator;
	NewProjectile.bPendingDestroy = false;

	return NewProjectile.ProjectileID;
}

void UUWProjectileSubsystem::DestroyProjectile(int32 ProjectileID)
{
	for (FUWProjectileInstance& Proj : Projectiles)
	{
		if (Proj.ProjectileID == ProjectileID)
		{
			Proj.bPendingDestroy = true;
			return;
		}
	}
}

int32 UUWProjectileSubsystem::GetProjectileCount() const
{
	int32 Count = 0;
	for (const FUWProjectileInstance& Proj : Projectiles)
	{
		if (!Proj.bPendingDestroy)
		{
			++Count;
		}
	}
	return Count;
}

// ============================================================================
// Tick
// ============================================================================

void UUWProjectileSubsystem::Tick(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWProjectileSubsystem);

	if (Projectiles.Num() == 0)
	{
		return;
	}

	SimulateProjectiles(DeltaTime);
	ProcessCollisions(DeltaTime);
	CleanupDestroyedProjectiles();
}

TStatId UUWProjectileSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UUWProjectileSubsystem, STATGROUP_Game);
}

bool UUWProjectileSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Run in game and PIE worlds only
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

// ============================================================================
// Simulation — position integration + lifetime countdown
// ============================================================================

void UUWProjectileSubsystem::SimulateProjectiles(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWProjectileSimulate);

	for (FUWProjectileInstance& Proj : Projectiles)
	{
		if (Proj.bPendingDestroy)
		{
			continue;
		}

		// Integrate position
		Proj.Position += Proj.Velocity * DeltaTime;

		// Decrement lifetime
		Proj.LifeRemaining -= DeltaTime;
		if (Proj.LifeRemaining <= 0.0f)
		{
			Proj.bPendingDestroy = true;
		}
	}
}

// ============================================================================
// Collision — sphere sweep along the velocity vector each frame
// ============================================================================

void UUWProjectileSubsystem::ProcessCollisions(float DeltaTime)
{
	SCOPE_CYCLE_COUNTER(STAT_UWProjectileCollisions);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (FUWProjectileInstance& Proj : Projectiles)
	{
		if (Proj.bPendingDestroy)
		{
			continue;
		}

		// Sweep from the previous position to the current position.
		// Previous position = current position - velocity * dt (we already integrated above).
		const FVector SweepStart = Proj.Position - (Proj.Velocity * DeltaTime);
		const FVector SweepEnd   = Proj.Position;

		// Skip degenerate sweeps (projectile didn't move)
		if (SweepStart.Equals(SweepEnd, KINDA_SMALL_NUMBER))
		{
			continue;
		}

		FCollisionShape SphereShape = FCollisionShape::MakeSphere(Proj.Radius);

		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(UWProjectileSweep), /*bTraceComplex=*/false);
		QueryParams.bReturnPhysicalMaterial = false;

		// Ignore the instigator so the projectile doesn't hit its owner
		AActor* InstigatorActor = Proj.Instigator.Get();
		if (InstigatorActor)
		{
			QueryParams.AddIgnoredActor(InstigatorActor);
		}

		FHitResult HitResult;
		const bool bHit = World->SweepSingleByChannel(
			HitResult,
			SweepStart,
			SweepEnd,
			FQuat::Identity,
			CollisionChannel,
			SphereShape,
			QueryParams);

		if (bHit)
		{
			AActor* HitActor = HitResult.GetActor();

			if (HitActor)
			{
				ApplyHitDamage(Proj, HitActor, HitResult);

				// Broadcast hit event
				OnProjectileHit.Broadcast(Proj.ProjectileID, HitActor, HitResult);
			}

			// Mark for removal regardless of whether the hit actor is valid
			// (we hit world geometry, static mesh, etc.)
			Proj.bPendingDestroy = true;

			// Snap position to impact point for any visual feedback
			Proj.Position = HitResult.ImpactPoint;
		}
	}
}

// ============================================================================
// Damage application — IUWDamageable preferred, UGameplayStatics fallback
// ============================================================================

void UUWProjectileSubsystem::ApplyHitDamage(
	const FUWProjectileInstance& Proj,
	AActor* HitActor,
	const FHitResult& HitResult)
{
	if (!HitActor || Proj.Damage <= 0.0f)
	{
		return;
	}

	AActor* InstigatorActor = Proj.Instigator.Get();

	// Prefer the project's own IUWDamageable interface
	if (HitActor->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
	{
		FUWDamageContext Context;
		Context.Instigator    = InstigatorActor;
		Context.DamageCauser  = nullptr;  // No causer actor — this is actorless
		Context.BaseDamage    = Proj.Damage;
		Context.DamageType    = Proj.DamageType;
		Context.HitBone       = HitResult.BoneName;
		Context.HitLocation   = HitResult.ImpactPoint;
		Context.HitNormal     = HitResult.ImpactNormal;

		IUWDamageable::Execute_ApplyDamage(HitActor, Context);
	}
	else
	{
		// Fallback to UE's built-in point damage
		AController* InstigatorController = nullptr;
		if (const APawn* InstigatorPawn = Cast<APawn>(InstigatorActor))
		{
			InstigatorController = InstigatorPawn->GetController();
		}

		UGameplayStatics::ApplyPointDamage(
			HitActor,
			Proj.Damage,
			Proj.Velocity.GetSafeNormal(),
			HitResult,
			InstigatorController,
			nullptr,  // DamageCauser — no actor
			nullptr   // DamageTypeClass
		);
	}
}

// ============================================================================
// Cleanup — remove destroyed projectiles, broadcast events
// ============================================================================

void UUWProjectileSubsystem::CleanupDestroyedProjectiles()
{
	SCOPE_CYCLE_COUNTER(STAT_UWProjectileCleanup);

	// Iterate backwards so we can RemoveAtSwap without invalidating indices
	for (int32 i = Projectiles.Num() - 1; i >= 0; --i)
	{
		if (Projectiles[i].bPendingDestroy)
		{
			const int32 DestroyedID = Projectiles[i].ProjectileID;

			// Broadcast destruction event before removing
			OnProjectileDestroyed.Broadcast(DestroyedID);

			// Swap-remove for O(1) deletion — order doesn't matter
			Projectiles.RemoveAtSwap(i, EAllowShrinking::No);
		}
	}

	// Periodically shrink if the array is mostly empty
	if (Projectiles.Num() == 0 && Projectiles.GetSlack() > 64)
	{
		Projectiles.Shrink();
	}
}
