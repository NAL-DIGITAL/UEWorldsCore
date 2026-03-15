// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWProjectile.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Core/UWGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

AUWProjectile::AUWProjectile()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	// Collision sphere
	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	CollisionComponent->InitSphereRadius(10.0f);
	CollisionComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	CollisionComponent->SetCollisionObjectType(ECC_WorldDynamic);
	CollisionComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
	CollisionComponent->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	CollisionComponent->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	CollisionComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	SetRootComponent(CollisionComponent);

	// Visual mesh
	MeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeshComponent"));
	MeshComponent->SetupAttachment(CollisionComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Projectile movement
	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = CollisionComponent;
	ProjectileMovement->InitialSpeed = Speed;
	ProjectileMovement->MaxSpeed = Speed;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;
	ProjectileMovement->ProjectileGravityScale = GravityScale;
}

void AUWProjectile::BeginPlay()
{
	Super::BeginPlay();

	// Apply configured values to the movement component
	ProjectileMovement->InitialSpeed = Speed;
	ProjectileMovement->MaxSpeed = Speed;
	ProjectileMovement->ProjectileGravityScale = GravityScale;

	// Register hit callback
	CollisionComponent->OnComponentHit.AddDynamic(this, &AUWProjectile::OnHit);

	// Ignore the instigator so we don't immediately collide with them
	if (GetInstigator())
	{
		CollisionComponent->MoveIgnoreActors.Add(GetInstigator());
	}

	// Self-destruct after LifeSpan seconds
	SetLifeSpan(LifeSpan);

	// Default damage type if not set
	if (!DamageType.IsValid())
	{
		DamageType = UWTags::Damage_Physical.GetTag();
	}
}

void AUWProjectile::InitVelocity(const FVector& Direction)
{
	if (ProjectileMovement)
	{
		ProjectileMovement->Velocity = Direction.GetSafeNormal() * Speed;
	}
}

void AUWProjectile::OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& HitResult)
{
	if (!HasAuthority())
	{
		return;
	}

	// Apply direct damage to the hit actor
	if (OtherActor && OtherActor != GetInstigator())
	{
		ApplyDirectDamage(OtherActor, HitResult);
	}

	// Broadcast events
	OnProjectileHit.Broadcast(this, HitResult);
	K2_OnImpact(HitResult);

	// Explode on impact if configured
	if (bExplodeOnImpact && ExplosionRadius > 0.0f)
	{
		Explode();
	}
	else
	{
		Destroy();
	}
}

void AUWProjectile::ApplyDirectDamage(AActor* HitActor, const FHitResult& HitResult)
{
	if (!HitActor)
	{
		return;
	}

	if (HitActor->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
	{
		FUWDamageContext Context;
		Context.Instigator = InstigatorController ? static_cast<APawn*>(InstigatorController->GetPawn()) : GetInstigator();
		Context.DamageCauser = this;
		Context.BaseDamage = Damage;
		Context.DamageType = DamageType;
		Context.HitBone = HitResult.BoneName;
		Context.HitLocation = HitResult.ImpactPoint;
		Context.HitNormal = HitResult.ImpactNormal;

		IUWDamageable::Execute_ApplyDamage(HitActor, Context);
	}
	else
	{
		UGameplayStatics::ApplyPointDamage(
			HitActor,
			Damage,
			GetVelocity().GetSafeNormal(),
			HitResult,
			InstigatorController,
			this,
			nullptr);
	}

	// Broadcast damage event for AI and scoring systems
	AActor* InstigatorActor = InstigatorController ? static_cast<AActor*>(InstigatorController->GetPawn()) : GetInstigator();
	OnDamageDealt.Broadcast(HitActor, Damage, DamageType, InstigatorActor);
}

void AUWProjectile::Explode()
{
	if (bHasExploded)
	{
		return;
	}

	bHasExploded = true;

	if (HasAuthority() && ExplosionRadius > 0.0f)
	{
		TArray<AActor*> IgnoreActors;
		IgnoreActors.Add(this);

		UGameplayStatics::ApplyRadialDamageWithFalloff(
			GetWorld(),
			ExplosionDamage,                     // BaseDamage
			ExplosionDamage * 0.1f,              // MinimumDamage
			GetActorLocation(),                   // Origin
			ExplosionRadius * 0.25f,             // DamageInnerRadius
			ExplosionRadius,                      // DamageOuterRadius
			1.0f,                                 // DamageFalloff exponent
			nullptr,                              // DamageTypeClass
			IgnoreActors,                         // IgnoreActors
			this,                                 // DamageCauser
			InstigatorController,                 // InstigatedByController
			ECC_Visibility                        // DamagePreventionChannel
		);

		// Also apply to IUWDamageable actors in radius
		TArray<FOverlapResult> Overlaps;
		FCollisionShape Shape = FCollisionShape::MakeSphere(ExplosionRadius);
		FCollisionQueryParams QueryParams;
		QueryParams.AddIgnoredActor(this);

		if (GetWorld()->OverlapMultiByChannel(Overlaps, GetActorLocation(), FQuat::Identity,
			ECC_Visibility, Shape, QueryParams))
		{
			TSet<AActor*> DamagedActors;
			for (const FOverlapResult& Overlap : Overlaps)
			{
				AActor* OverlapActor = Overlap.GetActor();
				if (!OverlapActor || DamagedActors.Contains(OverlapActor))
				{
					continue;
				}

				if (!OverlapActor->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
				{
					continue;
				}

				DamagedActors.Add(OverlapActor);

				// Distance-based falloff
				const float Distance = FVector::Dist(GetActorLocation(), OverlapActor->GetActorLocation());
				const float Alpha = FMath::Clamp(1.0f - (Distance / ExplosionRadius), 0.0f, 1.0f);
				const float FinalDamage = ExplosionDamage * Alpha;

				if (FinalDamage <= 0.0f)
				{
					continue;
				}

				FUWDamageContext Context;
				Context.Instigator = InstigatorController ? static_cast<APawn*>(InstigatorController->GetPawn()) : GetInstigator();
				Context.DamageCauser = this;
				Context.BaseDamage = FinalDamage;
				Context.DamageType = DamageType;
				Context.HitLocation = OverlapActor->GetActorLocation();
				Context.HitNormal = (OverlapActor->GetActorLocation() - GetActorLocation()).GetSafeNormal();

				IUWDamageable::Execute_ApplyDamage(OverlapActor, Context);
			}
		}
	}

	// Spawn explosion VFX
	UNiagaraSystem* VFX = ExplosionVFX.Get();
	if (!VFX)
	{
		VFX = ExplosionVFX.LoadSynchronous();
	}
	if (VFX)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(
			GetWorld(), VFX, GetActorLocation(), GetActorRotation());
	}

	OnProjectileExplode.Broadcast(this);
	K2_OnExplode();

	Destroy();
}
