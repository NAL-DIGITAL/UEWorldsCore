// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWTowerBase.h"
#include "Objects/UWTDLane.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWObjects.h"

AUWTowerBase::AUWTowerBase()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	// Root mesh
	TowerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TowerMesh"));
	RootComponent = TowerMesh;
	TowerMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	// Muzzle point
	MuzzlePoint = CreateDefaultSubobject<USceneComponent>(TEXT("MuzzlePoint"));
	MuzzlePoint->SetupAttachment(TowerMesh);
	MuzzlePoint->SetRelativeLocation(FVector(0.0f, 0.0f, 200.0f));

	// Detection range sphere
	DetectionRange = CreateDefaultSubobject<USphereComponent>(TEXT("DetectionRange"));
	DetectionRange->SetupAttachment(TowerMesh);
	DetectionRange->SetSphereRadius(AttackRange);
	DetectionRange->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DetectionRange->SetGenerateOverlapEvents(true);
	DetectionRange->SetCanEverAffectNavigation(false);
	DetectionRange->ShapeColor = FColor::Yellow;
	// Don't render the sphere in game
	DetectionRange->SetHiddenInGame(true);
}

void AUWTowerBase::BeginPlay()
{
	Super::BeginPlay();

	// Track initial placement cost
	TotalInvestedCost = PlacementCost;

	// Bind overlap events
	DetectionRange->OnComponentBeginOverlap.AddDynamic(this, &AUWTowerBase::OnDetectionBeginOverlap);
	DetectionRange->OnComponentEndOverlap.AddDynamic(this, &AUWTowerBase::OnDetectionEndOverlap);

	// Set initial detection radius
	UpdateDetectionRadius();
}

void AUWTowerBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		// Clients only do visual rotation tracking
		if (IsValid(CurrentTarget))
		{
			RotateTowardsTarget(DeltaTime);
		}
		return;
	}

	// Server logic: find target, rotate, attack
	TimeSinceLastAttack += DeltaTime;

	// Clean up stale references
	CleanupOverlappingEnemies();

	// Check if current target is still valid
	if (CurrentTarget)
	{
		// Check if target is still alive and in range
		bool bTargetValid = IsValid(CurrentTarget) && !CurrentTarget->IsActorBeingDestroyed();
		if (bTargetValid)
		{
			const float DistSq = FVector::DistSquared(GetActorLocation(), CurrentTarget->GetActorLocation());
			const float EffRange = GetEffectiveRange();
			// Allow a small buffer beyond effective range to avoid target flickering
			bTargetValid = DistSq <= FMath::Square(EffRange * 1.1f);
		}

		if (!bTargetValid)
		{
			CurrentTarget = nullptr;
			OnTargetLost.Broadcast(this);
		}
	}

	// Acquire new target if needed
	if (!CurrentTarget)
	{
		AActor* NewTarget = FindBestTarget();
		if (NewTarget)
		{
			CurrentTarget = NewTarget;
			OnTargetAcquired.Broadcast(this, NewTarget);
		}
	}

	// Rotate toward target
	if (IsValid(CurrentTarget))
	{
		RotateTowardsTarget(DeltaTime);

		// Attack if cooldown is ready
		if (CanAttack())
		{
			Attack();
		}
	}
}

AActor* AUWTowerBase::FindBestTarget() const
{
	if (OverlappingEnemies.Num() == 0)
	{
		return nullptr;
	}

	const float EffRange = GetEffectiveRange();
	const float EffRangeSq = FMath::Square(EffRange);
	const FVector TowerLoc = GetActorLocation();

	AActor* BestTarget = nullptr;
	float BestScore = -MAX_FLT;

	for (const TWeakObjectPtr<AActor>& WeakEnemy : OverlappingEnemies)
	{
		AActor* Enemy = WeakEnemy.Get();
		if (!IsValid(Enemy) || Enemy->IsActorBeingDestroyed())
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(TowerLoc, Enemy->GetActorLocation());
		if (DistSq > EffRangeSq)
		{
			continue;
		}

		// Prioritize enemies closest to the tower (simple first-in-range priority).
		// Negative distance so closer enemies score higher.
		float Score = -FMath::Sqrt(DistSq);

		if (Score > BestScore)
		{
			BestScore = Score;
			BestTarget = Enemy;
		}
	}

	return BestTarget;
}

void AUWTowerBase::RotateTowardsTarget(float DeltaTime)
{
	if (!IsValid(CurrentTarget))
	{
		return;
	}

	const FVector TargetLoc = CurrentTarget->GetActorLocation();
	const FVector TowerLoc = GetActorLocation();
	const FVector Direction = (TargetLoc - TowerLoc).GetSafeNormal2D();

	if (Direction.IsNearlyZero())
	{
		return;
	}

	const FRotator DesiredRotation = Direction.Rotation();
	const FRotator CurrentRotation = GetActorRotation();

	// Only rotate yaw for tower tracking
	const float MaxDelta = TurnSpeed * DeltaTime;
	const float YawDiff = FRotator::NormalizeAxis(DesiredRotation.Yaw - CurrentRotation.Yaw);
	const float ClampedYaw = FMath::Clamp(YawDiff, -MaxDelta, MaxDelta);

	FRotator NewRotation = CurrentRotation;
	NewRotation.Yaw += ClampedYaw;
	SetActorRotation(NewRotation);
}

void AUWTowerBase::Attack()
{
	if (!IsValid(CurrentTarget))
	{
		return;
	}

	TimeSinceLastAttack = 0.0f;

	AActor* Target = CurrentTarget;

	if (ProjectileClass)
	{
		// Spawn a projectile from the muzzle point toward the target
		const FVector SpawnLoc = MuzzlePoint->GetComponentLocation();
		const FRotator SpawnRot = (Target->GetActorLocation() - SpawnLoc).Rotation();

		FActorSpawnParameters SpawnParams;
		SpawnParams.Owner = this;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		AActor* Projectile = GetWorld()->SpawnActor<AActor>(ProjectileClass, SpawnLoc, SpawnRot, SpawnParams);
		if (Projectile)
		{
			UE_LOG(LogUWTD, Verbose, TEXT("Tower %s fired projectile %s at %s"),
				*GetName(), *Projectile->GetName(), *Target->GetName());
		}
	}
	else
	{
		// Instant damage (hitscan / melee tower)
		const float Damage = GetEffectiveDamage();
		FDamageEvent DamageEvent;
		Target->TakeDamage(Damage, DamageEvent, GetInstigatorController(), this);

		UE_LOG(LogUWTD, Verbose, TEXT("Tower %s dealt %.1f instant damage to %s"),
			*GetName(), Damage, *Target->GetName());
	}

	K2_OnTowerAttack(Target);
}

bool AUWTowerBase::CanAttack() const
{
	if (AttackRate <= 0.0f)
	{
		return false;
	}

	const float AttackInterval = 1.0f / AttackRate;
	return TimeSinceLastAttack >= AttackInterval;
}

bool AUWTowerBase::Upgrade()
{
	if (UpgradeLevel >= MaxUpgradeLevel)
	{
		UE_LOG(LogUWTD, Warning, TEXT("Tower %s already at max level %d"), *GetName(), MaxUpgradeLevel);
		return false;
	}

	UpgradeLevel++;
	TotalInvestedCost += UpgradeCost;

	// Update detection sphere for new range
	UpdateDetectionRadius();

	OnTowerUpgraded.Broadcast(this, UpgradeLevel);
	K2_OnTowerUpgraded(UpgradeLevel);

	UE_LOG(LogUWTD, Log, TEXT("Tower %s upgraded to level %d (Damage: %.1f, Range: %.1f)"),
		*GetName(), UpgradeLevel, GetEffectiveDamage(), GetEffectiveRange());

	return true;
}

int32 AUWTowerBase::GetSellValue() const
{
	// 60% of total invested cost
	return FMath::RoundToInt(static_cast<float>(TotalInvestedCost) * 0.6f);
}

float AUWTowerBase::GetEffectiveRange() const
{
	if (UpgradeLevel <= 1)
	{
		return AttackRange;
	}

	// Compound multiplier: range * multiplier^(level-1)
	return AttackRange * FMath::Pow(UpgradeRangeMultiplier, static_cast<float>(UpgradeLevel - 1));
}

float AUWTowerBase::GetEffectiveDamage() const
{
	if (UpgradeLevel <= 1)
	{
		return AttackDamage;
	}

	// Compound multiplier: damage * multiplier^(level-1)
	return AttackDamage * FMath::Pow(UpgradeDamageMultiplier, static_cast<float>(UpgradeLevel - 1));
}

void AUWTowerBase::UpdateDetectionRadius()
{
	if (DetectionRange)
	{
		DetectionRange->SetSphereRadius(GetEffectiveRange());
	}
}

void AUWTowerBase::CleanupOverlappingEnemies()
{
	OverlappingEnemies.RemoveAll([](const TWeakObjectPtr<AActor>& Ref)
	{
		return !Ref.IsValid();
	});
}

void AUWTowerBase::OnDetectionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	// Only track pawns (enemies are pawns)
	if (!Cast<APawn>(OtherActor))
	{
		return;
	}

	OverlappingEnemies.AddUnique(OtherActor);
}

void AUWTowerBase::OnDetectionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor)
	{
		return;
	}

	OverlappingEnemies.Remove(OtherActor);
}

void AUWTowerBase::OnRep_CurrentTarget()
{
	// Client-side notification — can be used for UI updates or visual effects
}

void AUWTowerBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWTowerBase, CurrentTarget);
}
