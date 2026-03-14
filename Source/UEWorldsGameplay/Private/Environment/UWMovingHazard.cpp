// Copyright NALWorlds Team. All Rights Reserved.

#include "Environment/UWMovingHazard.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Core/UWGameplayTags.h"
#include "Engine/DamageEvents.h"
#include "Net/UnrealNetwork.h"
#include "UEWorldsGameplay.h"

AUWMovingHazard::AUWMovingHazard()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	PivotRoot = CreateDefaultSubobject<USceneComponent>(TEXT("PivotRoot"));
	RootComponent = PivotRoot;

	HazardMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HazardMesh"));
	HazardMesh->SetupAttachment(PivotRoot);
	HazardMesh->SetMobility(EComponentMobility::Movable);
	HazardMesh->SetCollisionProfileName(TEXT("NoCollision"));

	DamageZone = CreateDefaultSubobject<USphereComponent>(TEXT("DamageZone"));
	DamageZone->SetupAttachment(HazardMesh);
	DamageZone->SetSphereRadius(100.0f);
	DamageZone->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	DamageZone->SetGenerateOverlapEvents(true);

	SplinePath = CreateDefaultSubobject<USplineComponent>(TEXT("SplinePath"));
	SplinePath->SetupAttachment(PivotRoot);

	// Default damage type
	DamageType = UWTags::Damage_Physical;
}

void AUWMovingHazard::BeginPlay()
{
	Super::BeginPlay();

	DamageZone->OnComponentBeginOverlap.AddDynamic(this, &AUWMovingHazard::HandleBeginOverlap);

	// Initialize pendulum at rest (starting at max angle)
	if (MovementMode == EUWMovingHazardMode::Pendulum)
	{
		CurrentPendulumAngle = FMath::DegreesToRadians(PendulumAngle);
		PendulumVelocity = 0.0f;
	}

	// Validate waypoints for waypoint-based modes
	if ((MovementMode == EUWMovingHazardMode::PingPong || MovementMode == EUWMovingHazardMode::Loop)
		&& Waypoints.Num() < 2)
	{
		UE_LOG(LogUWEnvironment, Warning, TEXT("MovingHazard %s: PingPong/Loop mode requires at least 2 waypoints"), *GetName());
	}
}

void AUWMovingHazard::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!IsActive())
	{
		return;
	}

	switch (MovementMode)
	{
	case EUWMovingHazardMode::PingPong:
	case EUWMovingHazardMode::Loop:
		UpdateWaypointMovement(DeltaTime);
		break;

	case EUWMovingHazardMode::Rotate:
		UpdateRotation(DeltaTime);
		break;

	case EUWMovingHazardMode::Pendulum:
		UpdatePendulum(DeltaTime);
		break;
	}
}

void AUWMovingHazard::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!OtherActor || !HasAuthority() || !IsActive())
	{
		return;
	}

	if (OtherActor == this)
	{
		return;
	}

	TryApplyContactDamage(OtherActor);
}

void AUWMovingHazard::TryApplyContactDamage(AActor* TargetActor)
{
	if (!TargetActor)
	{
		return;
	}

	// Check per-actor cooldown
	TWeakObjectPtr<AActor> WeakActor = TargetActor;
	const float CurrentTime = GetWorld()->GetTimeSeconds();

	if (const float* LastTime = LastDamageTime.Find(WeakActor))
	{
		if (CurrentTime - *LastTime < DamageCooldown)
		{
			return;
		}
	}

	LastDamageTime.FindOrAdd(WeakActor) = CurrentTime;

	// Apply damage
	float ActualDamage = 0.0f;

	FUWDamageContext DmgContext;
	DmgContext.Instigator = this;
	DmgContext.DamageCauser = this;
	DmgContext.BaseDamage = ContactDamage;
	DmgContext.DamageType = DamageType;
	DmgContext.HitLocation = TargetActor->GetActorLocation();

	if (TargetActor->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
	{
		ActualDamage = IUWDamageable::Execute_ApplyDamage(TargetActor, DmgContext);
	}
	else
	{
		FDamageEvent DamageEvent;
		ActualDamage = TargetActor->TakeDamage(ContactDamage, DamageEvent, nullptr, this);
	}

	// Apply knockback
	if (KnockbackForce > 0.0f)
	{
		ApplyKnockback(TargetActor);
	}

	// Fire events
	OnContactDamage.Broadcast(this, TargetActor, ActualDamage);
	K2_OnContactDamage(TargetActor, ActualDamage);

	// Send signal
	FUWSignalPayload ContactPayload;
	ContactPayload.SignalName = FName(TEXT("ContactDamage"));
	ContactPayload.RelatedActor = TargetActor;
	ContactPayload.Value = ActualDamage;
	ContactPayload.Location = TargetActor->GetActorLocation();
	SendSignal(FName(TEXT("ContactDamage")), ContactPayload);

	UE_LOG(LogUWEnvironment, Verbose, TEXT("MovingHazard %s: Dealt %.1f damage to %s"),
		*GetName(), ActualDamage, *TargetActor->GetName());
}

void AUWMovingHazard::ApplyKnockback(AActor* TargetActor) const
{
	if (!TargetActor)
	{
		return;
	}

	// Direction: from hazard mesh center toward target
	const FVector KnockbackDir = (TargetActor->GetActorLocation() - HazardMesh->GetComponentLocation()).GetSafeNormal();

	ACharacter* Character = Cast<ACharacter>(TargetActor);
	if (Character && Character->GetCharacterMovement())
	{
		const FVector LaunchVel = KnockbackDir * KnockbackForce;
		Character->LaunchCharacter(LaunchVel, true, true);
	}
	else
	{
		UPrimitiveComponent* PrimComp = Cast<UPrimitiveComponent>(TargetActor->GetRootComponent());
		if (PrimComp && PrimComp->IsSimulatingPhysics())
		{
			PrimComp->AddImpulse(KnockbackDir * KnockbackForce, NAME_None, true);
		}
	}
}

void AUWMovingHazard::UpdateWaypointMovement(float DeltaTime)
{
	if (Waypoints.Num() < 2)
	{
		return;
	}

	// Use spline if available and has length, otherwise use direct waypoints
	const bool bUseSpline = SplinePath && SplinePath->GetSplineLength() > 0.0f;

	if (bUseSpline)
	{
		const float SplineLength = SplinePath->GetSplineLength();
		const float SpeedNormalized = MoveSpeed / SplineLength;

		SplineProgress += SpeedNormalized * DeltaTime * MoveDirection;

		if (MovementMode == EUWMovingHazardMode::Loop)
		{
			if (SplineProgress >= 1.0f)
			{
				SplineProgress = FMath::Fmod(SplineProgress, 1.0f);
			}
			else if (SplineProgress < 0.0f)
			{
				SplineProgress += 1.0f;
			}
		}
		else // PingPong
		{
			if (SplineProgress >= 1.0f)
			{
				SplineProgress = 1.0f;
				MoveDirection = -1;
			}
			else if (SplineProgress <= 0.0f)
			{
				SplineProgress = 0.0f;
				MoveDirection = 1;
			}
		}

		const float Distance = SplineProgress * SplineLength;
		const FVector NewLocation = SplinePath->GetLocationAtDistanceAlongSpline(Distance, ESplineCoordinateSpace::World);
		HazardMesh->SetWorldLocation(NewLocation);
	}
	else
	{
		// Direct waypoint interpolation
		const FVector CurrentLocation = HazardMesh->GetComponentLocation();
		const FVector TargetLocation = GetWaypointWorldLocation(CurrentWaypointIndex);
		const FVector Direction = (TargetLocation - CurrentLocation).GetSafeNormal();
		const float DistToTarget = FVector::Distance(CurrentLocation, TargetLocation);
		const float MoveDistance = MoveSpeed * DeltaTime;

		if (MoveDistance >= DistToTarget)
		{
			// Reached waypoint
			HazardMesh->SetWorldLocation(TargetLocation);

			if (MovementMode == EUWMovingHazardMode::Loop)
			{
				CurrentWaypointIndex = (CurrentWaypointIndex + 1) % Waypoints.Num();
			}
			else // PingPong
			{
				CurrentWaypointIndex += MoveDirection;
				if (CurrentWaypointIndex >= Waypoints.Num() - 1)
				{
					CurrentWaypointIndex = Waypoints.Num() - 1;
					MoveDirection = -1;
				}
				else if (CurrentWaypointIndex <= 0)
				{
					CurrentWaypointIndex = 0;
					MoveDirection = 1;
				}
			}
		}
		else
		{
			HazardMesh->SetWorldLocation(CurrentLocation + Direction * MoveDistance);
		}
	}
}

void AUWMovingHazard::UpdateRotation(float DeltaTime)
{
	AccumulatedRotation += RotationSpeed * DeltaTime;
	if (AccumulatedRotation >= 360.0f)
	{
		AccumulatedRotation -= 360.0f;
	}

	// Rotate the hazard mesh around the pivot
	HazardMesh->SetRelativeRotation(FRotator(0.0f, AccumulatedRotation, 0.0f));
}

void AUWMovingHazard::UpdatePendulum(float DeltaTime)
{
	// Simple pendulum physics: angular acceleration = -(g/L) * sin(theta)
	// Simplified: we use a fixed "gravity" factor for consistent gameplay feel
	static constexpr float PendulumGravity = 9.8f;
	static constexpr float PendulumLength = 1.0f; // Normalized length

	const float MaxAngleRad = FMath::DegreesToRadians(PendulumAngle);

	// Angular acceleration
	const float AngularAcceleration = -(PendulumGravity / PendulumLength) * FMath::Sin(CurrentPendulumAngle);

	PendulumVelocity += AngularAcceleration * DeltaTime;

	CurrentPendulumAngle += PendulumVelocity * DeltaTime;

	// Clamp to max angle and reflect velocity to maintain consistent amplitude
	if (FMath::Abs(CurrentPendulumAngle) > MaxAngleRad)
	{
		CurrentPendulumAngle = FMath::Sign(CurrentPendulumAngle) * MaxAngleRad;
		PendulumVelocity = 0.0f;
	}

	// Apply rotation to the hazard mesh (swing in the local XZ plane)
	const float AngleDeg = FMath::RadiansToDegrees(CurrentPendulumAngle);
	HazardMesh->SetRelativeRotation(FRotator(AngleDeg, 0.0f, 0.0f));
}

FVector AUWMovingHazard::GetWaypointWorldLocation(int32 Index) const
{
	if (Index >= 0 && Index < Waypoints.Num())
	{
		return GetActorTransform().TransformPosition(Waypoints[Index]);
	}
	return GetActorLocation();
}
