// Copyright NALWorlds Team. All Rights Reserved.

#include "TowerDefense/UWTower.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/OverlapResult.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWGameplay.h"

AUWTower::AUWTower()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	TowerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TowerMesh"));
	RootComponent = TowerMesh;
	TowerMesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

	MuzzlePoint = CreateDefaultSubobject<USceneComponent>(TEXT("MuzzlePoint"));
	MuzzlePoint->SetupAttachment(TowerMesh);
	MuzzlePoint->SetRelativeLocation(FVector(0.0f, 0.0f, 200.0f));

	DetectionRange = CreateDefaultSubobject<USphereComponent>(TEXT("DetectionRange"));
	DetectionRange->SetupAttachment(TowerMesh);
	DetectionRange->SetSphereRadius(Range);
	DetectionRange->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DetectionRange->SetGenerateOverlapEvents(true);
	DetectionRange->SetCanEverAffectNavigation(false);
	DetectionRange->SetHiddenInGame(true);
	DetectionRange->ShapeColor = FColor::Yellow;

	// Default upgrade costs
	UpgradeCosts.Add(100);
	UpgradeCosts.Add(200);
	UpgradeCosts.Add(400);
}

void AUWTower::BeginPlay()
{
	Super::BeginPlay();

	DetectionRange->OnComponentBeginOverlap.AddDynamic(this, &AUWTower::OnDetectionBeginOverlap);
	DetectionRange->OnComponentEndOverlap.AddDynamic(this, &AUWTower::OnDetectionEndOverlap);

	UpdateDetectionRadius();
}

void AUWTower::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		// Clients only rotate toward target for visual feedback
		if (IsValid(CurrentTarget))
		{
			RotateTowardsTarget(DeltaTime);
		}
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	TimeSinceLastAttack += DeltaTime;
	CleanupOverlappingEnemies();

	// Validate current target
	if (CurrentTarget)
	{
		bool bValid = IsValid(CurrentTarget) && !CurrentTarget->IsActorBeingDestroyed();
		if (bValid)
		{
			const float DistSq = FVector::DistSquared(GetActorLocation(), CurrentTarget->GetActorLocation());
			bValid = DistSq <= FMath::Square(GetEffectiveRange() * 1.1f);
		}

		if (!bValid)
		{
			CurrentTarget = nullptr;
		}
	}

	// Acquire target
	if (!CurrentTarget)
	{
		CurrentTarget = FindBestTarget();
	}

	// Buff towers don't attack - they buff nearby towers
	if (TowerType == EUWTowerType::Buff)
	{
		if (TimeSinceLastAttack >= (1.0f / FMath::Max(FireRate, 0.01f)))
		{
			TimeSinceLastAttack = 0.0f;
			ApplyBuffToNearbyTowers();
		}
		return;
	}

	// Attack if we have a target
	if (IsValid(CurrentTarget))
	{
		RotateTowardsTarget(DeltaTime);

		const float AttackInterval = 1.0f / FMath::Max(FireRate, 0.01f);
		if (TimeSinceLastAttack >= AttackInterval)
		{
			Attack();
		}
	}
}

void AUWTower::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWTower, CurrentTarget);
	DOREPLIFETIME(AUWTower, UpgradeLevel);
	DOREPLIFETIME(AUWTower, TotalKills);
}

bool AUWTower::UpgradeTower()
{
	if (!HasAuthority())
	{
		return false;
	}

	if (!CanUpgrade())
	{
		return false;
	}

	UpgradeLevel++;
	UpdateDetectionRadius();

	OnTowerUpgraded.Broadcast(this, UpgradeLevel);
	K2_OnTowerUpgraded(UpgradeLevel);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("TowerUpgraded"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(UpgradeLevel);
	SendSignal(FName(TEXT("TowerUpgraded")), Payload);

	UE_LOG(LogUWGameplay, Verbose, TEXT("UWTower %s: Upgraded to level %d (Damage: %.1f, Range: %.1f)"),
		*GetName(), UpgradeLevel, GetEffectiveDamage(), GetEffectiveRange());

	return true;
}

int32 AUWTower::GetNextUpgradeCost() const
{
	if (!CanUpgrade())
	{
		return -1;
	}

	if (UpgradeCosts.IsValidIndex(UpgradeLevel))
	{
		return UpgradeCosts[UpgradeLevel];
	}

	// If no explicit cost, use a scaling formula
	return FMath::RoundToInt(100.0f * FMath::Pow(2.0f, static_cast<float>(UpgradeLevel)));
}

bool AUWTower::CanUpgrade() const
{
	return UpgradeLevel < 3;
}

float AUWTower::GetEffectiveDamage() const
{
	// Each upgrade level adds 50% more damage
	return Damage * (1.0f + 0.5f * static_cast<float>(UpgradeLevel));
}

float AUWTower::GetEffectiveRange() const
{
	// Each upgrade level adds 15% more range
	return Range * (1.0f + 0.15f * static_cast<float>(UpgradeLevel));
}

void AUWTower::ReportKill()
{
	TotalKills++;
}

void AUWTower::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Upgrade")))
	{
		UpgradeTower();
	}
	else if (SignalName == FName(TEXT("Activate")))
	{
		Activate();
	}
	else if (SignalName == FName(TEXT("Deactivate")))
	{
		Deactivate();
	}
}

void AUWTower::Reset()
{
	Super::Reset();

	UpgradeLevel = 0;
	CurrentTarget = nullptr;
	TotalKills = 0;
	TimeSinceLastAttack = 0.0f;
	OverlappingEnemies.Empty();
	UpdateDetectionRadius();
}

void AUWTower::OnRep_CurrentTarget()
{
	// Client visual update
}

void AUWTower::OnRep_UpgradeLevel()
{
	UpdateDetectionRadius();
}

AActor* AUWTower::FindBestTarget() const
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

		float Score = 0.0f;

		switch (TargetPriority)
		{
		case EUWTargetPriority::Nearest:
			Score = -FMath::Sqrt(DistSq); // Closest scores highest
			break;

		case EUWTargetPriority::Strongest:
			// Use health as a proxy (more health = higher score)
			if (APawn* Pawn = Cast<APawn>(Enemy))
			{
				// Try to get health via the metric system
				UFunction* GetHealthFunc = Enemy->FindFunction(FName(TEXT("GetHealth")));
				if (GetHealthFunc)
				{
					float Health = 0.0f;
					Enemy->ProcessEvent(GetHealthFunc, &Health);
					Score = Health;
				}
				else
				{
					Score = 100.0f; // Default if no health accessor
				}
			}
			break;

		case EUWTargetPriority::Weakest:
			if (APawn* Pawn = Cast<APawn>(Enemy))
			{
				UFunction* GetHealthFunc = Enemy->FindFunction(FName(TEXT("GetHealth")));
				if (GetHealthFunc)
				{
					float Health = 0.0f;
					Enemy->ProcessEvent(GetHealthFunc, &Health);
					Score = -Health; // Less health = higher score
				}
				else
				{
					Score = -100.0f;
				}
			}
			break;

		case EUWTargetPriority::First:
			// Assume enemies farther from tower along the lane direction are "first"
			// This is a simple heuristic; proper implementation would use lane progress
			Score = -FMath::Sqrt(DistSq);
			break;
		}

		if (Score > BestScore)
		{
			BestScore = Score;
			BestTarget = Enemy;
		}
	}

	return BestTarget;
}

void AUWTower::RotateTowardsTarget(float DeltaTime)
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
	const FRotator Current = GetActorRotation();
	const float MaxDelta = TurnSpeed * DeltaTime;
	const float YawDiff = FRotator::NormalizeAxis(DesiredRotation.Yaw - Current.Yaw);
	const float ClampedYaw = FMath::Clamp(YawDiff, -MaxDelta, MaxDelta);

	FRotator NewRotation = Current;
	NewRotation.Yaw += ClampedYaw;
	SetActorRotation(NewRotation);
}

void AUWTower::Attack()
{
	if (!IsValid(CurrentTarget))
	{
		return;
	}

	TimeSinceLastAttack = 0.0f;
	AActor* Target = CurrentTarget;
	const float EffDamage = GetEffectiveDamage();

	switch (TowerType)
	{
	case EUWTowerType::Projectile:
		if (ProjectileClass)
		{
			const FVector SpawnLoc = MuzzlePoint->GetComponentLocation();
			const FRotator SpawnRot = (Target->GetActorLocation() - SpawnLoc).Rotation();
			FActorSpawnParameters SpawnParams;
			SpawnParams.Owner = this;
			SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			GetWorld()->SpawnActor<AActor>(ProjectileClass, SpawnLoc, SpawnRot, SpawnParams);
		}
		else
		{
			// Instant hitscan damage
			FDamageEvent DamageEvent;
			Target->TakeDamage(EffDamage, DamageEvent, GetInstigatorController(), this);
		}
		break;

	case EUWTowerType::AOE:
		ApplyAOEDamage(Target);
		break;

	case EUWTowerType::Slow:
		ApplySlowEffect(Target);
		// Also apply minor damage
		{
			FDamageEvent DamageEvent;
			Target->TakeDamage(EffDamage * 0.3f, DamageEvent, GetInstigatorController(), this);
		}
		break;

	case EUWTowerType::Support:
		// Support towers don't attack enemies directly
		break;

	case EUWTowerType::Buff:
		// Handled in Tick
		break;
	}

	OnTowerFired.Broadcast(this, Target, EffDamage);
	K2_OnTowerAttack(Target);

	// Send signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("TowerFired"));
	Payload.bBoolValue = true;
	Payload.Value = EffDamage;
	Payload.RelatedActor = Target;
	SendSignal(FName(TEXT("TowerFired")), Payload);
}

void AUWTower::ApplyAOEDamage(AActor* Target)
{
	if (!Target)
	{
		return;
	}

	const float EffDamage = GetEffectiveDamage();
	const FVector Center = Target->GetActorLocation();

	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	GetWorld()->OverlapMultiByChannel(Overlaps, Center, FQuat::Identity,
		ECC_Pawn, FCollisionShape::MakeSphere(AOERadius), QueryParams);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* HitActor = Overlap.GetActor();
		if (!IsValid(HitActor) || HitActor == this)
		{
			continue;
		}

		if (!Cast<APawn>(HitActor))
		{
			continue;
		}

		// Damage falloff: full at center, 50% at edge
		const float Dist = FVector::Dist(Center, HitActor->GetActorLocation());
		const float Falloff = 1.0f - (Dist / AOERadius) * 0.5f;
		const float FinalDamage = EffDamage * FMath::Max(Falloff, 0.0f);

		FDamageEvent DamageEvent;
		HitActor->TakeDamage(FinalDamage, DamageEvent, GetInstigatorController(), this);
	}
}

void AUWTower::ApplySlowEffect(AActor* Target)
{
	if (!Target)
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(Target);
	if (!Character)
	{
		return;
	}

	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	const float OriginalSpeed = MoveComp->MaxWalkSpeed;
	MoveComp->MaxWalkSpeed *= (1.0f - SlowPercent);

	// Restore speed after duration using a timer
	FTimerHandle SlowTimerHandle;
	TWeakObjectPtr<ACharacter> WeakChar = Character;
	const float RestoreSpeed = OriginalSpeed;

	GetWorldTimerManager().SetTimer(SlowTimerHandle,
		[WeakChar, RestoreSpeed]()
		{
			if (ACharacter* Char = WeakChar.Get())
			{
				if (UCharacterMovementComponent* MC = Char->GetCharacterMovement())
				{
					MC->MaxWalkSpeed = RestoreSpeed;
				}
			}
		},
		SlowDuration, false);
}

void AUWTower::ApplyBuffToNearbyTowers()
{
	// Find all nearby UWTower actors and boost their stats temporarily
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	GetWorld()->OverlapMultiByChannel(Overlaps, GetActorLocation(), FQuat::Identity,
		ECC_WorldDynamic, FCollisionShape::MakeSphere(GetEffectiveRange()), QueryParams);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AUWTower* OtherTower = Cast<AUWTower>(Overlap.GetActor());
		if (!OtherTower || OtherTower == this)
		{
			continue;
		}

		// Send a buff signal to the other tower
		FUWSignalPayload Payload;
		Payload.SignalName = FName(TEXT("TowerBuff"));
		Payload.bBoolValue = true;
		Payload.Value = BuffMultiplier;
		Payload.RelatedActor = this;
		OtherTower->ReceiveSignal(this, FName(TEXT("TowerBuff")), Payload);
	}
}

void AUWTower::UpdateDetectionRadius()
{
	if (DetectionRange)
	{
		DetectionRange->SetSphereRadius(GetEffectiveRange());
	}
}

void AUWTower::CleanupOverlappingEnemies()
{
	OverlappingEnemies.RemoveAll([](const TWeakObjectPtr<AActor>& Ref)
	{
		return !Ref.IsValid();
	});
}

void AUWTower::OnDetectionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || OtherActor == this)
	{
		return;
	}

	if (!Cast<APawn>(OtherActor))
	{
		return;
	}

	// Don't target player-controlled pawns in standard TD
	if (ACharacter* Character = Cast<ACharacter>(OtherActor))
	{
		if (Character->IsPlayerControlled())
		{
			return;
		}
	}

	OverlappingEnemies.AddUnique(OtherActor);
}

void AUWTower::OnDetectionEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!OtherActor)
	{
		return;
	}

	OverlappingEnemies.Remove(OtherActor);
}
