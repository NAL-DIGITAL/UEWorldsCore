// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UWProjectile.generated.h"

class USphereComponent;
class UProjectileMovementComponent;
class UStaticMeshComponent;
class UNiagaraSystem;

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnProjectileHit, AUWProjectile*, Projectile, const FHitResult&, HitResult);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnProjectileExplode, AUWProjectile*, Projectile);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FUWOnProjectileDamageDealt, AActor*, DamagedActor, float, DamageAmount, const FGameplayTag&, DamageType, AActor*, Instigator);

/**
 * UWProjectile - Base projectile actor for projectile-type weapons.
 * Travels at a configured speed, hits or explodes on impact, and applies damage.
 * Replicated: spawned on server, movement replicated to clients.
 */
UCLASS(Blueprintable)
class UWCOMBAT_API AUWProjectile : public AActor
{
	GENERATED_BODY()

public:
	AUWProjectile();

	// ========== Components ==========

	/** Collision sphere for detecting overlaps and hits */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Combat|Components")
	TObjectPtr<USphereComponent> CollisionComponent;

	/** Handles projectile movement (speed, homing, gravity, bouncing) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Combat|Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	/** Optional visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW Combat|Components")
	TObjectPtr<UStaticMeshComponent> MeshComponent;

	// ========== Projectile Properties ==========

	/** Direct-hit damage */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Projectile", meta = (ClampMin = "0.0"))
	float Damage = 25.0f;

	/** Travel speed (cm/s) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Projectile", meta = (ClampMin = "0.0"))
	float Speed = 5000.0f;

	/** Time in seconds before the projectile auto-destroys */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Projectile", meta = (ClampMin = "0.0"))
	float LifeSpan = 5.0f;

	/** Gravity multiplier (0 = no gravity) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Projectile")
	float GravityScale = 0.0f;

	/** Explosion radius in cm. 0 = direct hit only, no explosion. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Explosion", meta = (ClampMin = "0.0"))
	float ExplosionRadius = 0.0f;

	/** Damage dealt at the centre of the explosion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Explosion", meta = (ClampMin = "0.0"))
	float ExplosionDamage = 50.0f;

	/** Damage type tag applied by this projectile */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Projectile")
	FGameplayTag DamageType;

	/** Controller responsible for this projectile (set by weapon component) */
	UPROPERTY(BlueprintReadWrite, Category = "UW Combat|Projectile")
	TObjectPtr<AController> InstigatorController;

	/** Whether the projectile should explode on impact (true) or only on manual call */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Combat|Explosion")
	bool bExplodeOnImpact = true;

	/** Niagara system to spawn at explosion */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Combat|VFX")
	TSoftObjectPtr<UNiagaraSystem> ExplosionVFX;

	// ========== Public Functions ==========

	/** Set the initial velocity direction. Called by the weapon component after spawn. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Projectile")
	void InitVelocity(const FVector& Direction);

	/** Manually trigger an explosion at the current location. */
	UFUNCTION(BlueprintCallable, Category = "UW Combat|Projectile")
	void Explode();

	// ========== Events ==========

	/** Broadcast when the projectile hits something */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnProjectileHit OnProjectileHit;

	/** Broadcast when the projectile explodes */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnProjectileExplode OnProjectileExplode;

	/** Broadcast when projectile damage is applied to an actor */
	UPROPERTY(BlueprintAssignable, Category = "UW Combat|Events")
	FUWOnProjectileDamageDealt OnDamageDealt;

	/** Blueprint override for impact logic */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Combat|Events", meta = (DisplayName = "On Impact"))
	void K2_OnImpact(const FHitResult& HitResult);

	/** Blueprint override for explosion logic */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Combat|Events", meta = (DisplayName = "On Explode"))
	void K2_OnExplode();

protected:
	virtual void BeginPlay() override;

	/** Called when the projectile movement component reports a hit */
	UFUNCTION()
	void OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& HitResult);

	/** Apply direct damage to a single actor via IUWDamageable or fallback */
	void ApplyDirectDamage(AActor* HitActor, const FHitResult& HitResult);

private:
	/** Whether the projectile has already exploded (prevents double-explosion) */
	bool bHasExploded = false;
};
