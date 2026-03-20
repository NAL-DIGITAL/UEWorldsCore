// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWBall.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWBall::AUWBall()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	// Ball mesh — root component, simulates physics
	BallMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BallMesh"));
	RootComponent = BallMesh;
	BallMesh->SetSimulatePhysics(true);
	BallMesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	BallMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	BallMesh->BodyInstance.SetMassOverride(BallMass);
	BallMesh->SetEnableGravity(true);
	BallMesh->SetNotifyRigidBodyCollision(true);
	BallMesh->OnComponentHit.AddDynamic(this, &AUWBall::OnBallHit);

	// Interaction range — larger sphere for pickup detection
	InteractionRange = CreateDefaultSubobject<USphereComponent>(TEXT("InteractionRange"));
	InteractionRange->SetupAttachment(BallMesh);
	InteractionRange->SetSphereRadius(100.0f);
	InteractionRange->SetCollisionProfileName(TEXT("OverlapAllDynamic"));
	InteractionRange->SetGenerateOverlapEvents(true);
}

void AUWBall::BeginPlay()
{
	Super::BeginPlay();

	// Apply configured radius and mass
	if (BallMesh)
	{
		BallMesh->SetWorldScale3D(FVector(BallRadius / 25.0f)); // Scale relative to default 25 radius
		BallMesh->BodyInstance.SetMassOverride(BallMass);
	}
}

void AUWBall::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Update pickup cooldown
	if (PickupCooldownTimer > 0.0f)
	{
		PickupCooldownTimer -= DeltaTime;
		if (PickupCooldownTimer < 0.0f)
		{
			PickupCooldownTimer = 0.0f;
		}
	}

	// Follow carrier if carried
	if (Carrier.IsValid())
	{
		APawn* CarrierPawn = Carrier.Get();
		if (CarrierPawn)
		{
			// Position ball in front of carrier
			const FVector CarrierLocation = CarrierPawn->GetActorLocation();
			const FVector CarrierForward = CarrierPawn->GetActorForwardVector();
			const FVector BallPosition = CarrierLocation + CarrierForward * 80.0f + FVector(0.0f, 0.0f, 50.0f);
			SetActorLocation(BallPosition);

			// Enforce carry speed limit
			if (ACharacter* CarrierCharacter = Cast<ACharacter>(CarrierPawn))
			{
				if (UCharacterMovementComponent* MoveComp = CarrierCharacter->GetCharacterMovement())
				{
					if (MoveComp->MaxWalkSpeed > MaxCarrySpeed)
					{
						MoveComp->MaxWalkSpeed = MaxCarrySpeed;
					}
				}
			}
		}
		else
		{
			// Carrier is gone — drop the ball
			Drop();
		}
	}
}

void AUWBall::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWBall, Carrier);
	DOREPLIFETIME(AUWBall, LastTouchedBy);
}

bool AUWBall::TryPickup(APawn* InPawn)
{
	if (!InPawn)
	{
		return false;
	}

	if (!bCanBeCarried)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("Ball %s: Cannot be carried (kick-only mode)"), *GetName());
		return false;
	}

	if (IsCarried())
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("Ball %s: Already carried by %s"), *GetName(),
			*Carrier.Get()->GetName());
		return false;
	}

	if (PickupCooldownTimer > 0.0f)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("Ball %s: Pickup on cooldown (%.2fs remaining)"), *GetName(),
			PickupCooldownTimer);
		return false;
	}

	AttachToCarrier(InPawn);
	LastTouchedBy = InPawn;
	OnBallPickedUp.Broadcast(InPawn);

	UE_LOG(LogUWObjects, Log, TEXT("Ball %s: Picked up by %s"), *GetName(), *InPawn->GetName());
	return true;
}

void AUWBall::Drop()
{
	if (!IsCarried())
	{
		return;
	}

	UE_LOG(LogUWObjects, Log, TEXT("Ball %s: Dropped"), *GetName());

	DetachFromCarrier();
	PickupCooldownTimer = PickupCooldown;
	OnBallDropped.Broadcast();
}

void AUWBall::Kick(FVector Direction, float Force)
{
	// If carried, drop first
	if (IsCarried())
	{
		APawn* KickingPawn = Carrier.Get();
		DetachFromCarrier();
		PickupCooldownTimer = PickupCooldown;

		if (KickingPawn)
		{
			LastTouchedBy = KickingPawn;
			OnBallKicked.Broadcast(KickingPawn, Direction);
		}
	}

	// Apply impulse
	if (BallMesh && !Direction.IsNearlyZero())
	{
		Direction.Normalize();
		BallMesh->AddImpulse(Direction * Force, NAME_None, true);
	}

	UE_LOG(LogUWObjects, Verbose, TEXT("Ball %s: Kicked with force %.1f"), *GetName(), Force);
}

void AUWBall::Throw(FVector Direction)
{
	if (!IsCarried())
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("Ball %s: Cannot throw — not carried"), *GetName());
		return;
	}

	APawn* ThrowingPawn = Carrier.Get();
	DetachFromCarrier();
	PickupCooldownTimer = PickupCooldown;

	// Apply throw impulse
	if (BallMesh && !Direction.IsNearlyZero())
	{
		Direction.Normalize();
		BallMesh->AddImpulse(Direction * ThrowForce, NAME_None, true);
	}

	if (ThrowingPawn)
	{
		LastTouchedBy = ThrowingPawn;
		OnBallKicked.Broadcast(ThrowingPawn, Direction);
	}

	UE_LOG(LogUWObjects, Log, TEXT("Ball %s: Thrown by %s"), *GetName(),
		ThrowingPawn ? *ThrowingPawn->GetName() : TEXT("Unknown"));
}

void AUWBall::ResetToLocation(FVector Location)
{
	// Drop if carried
	if (IsCarried())
	{
		DetachFromCarrier();
	}

	// Teleport and zero velocity
	SetActorLocation(Location);
	if (BallMesh)
	{
		BallMesh->SetPhysicsLinearVelocity(FVector::ZeroVector);
		BallMesh->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
	}

	PickupCooldownTimer = PickupCooldown;

	UE_LOG(LogUWObjects, Log, TEXT("Ball %s: Reset to location %s"), *GetName(), *Location.ToString());
}

bool AUWBall::IsCarried() const
{
	return Carrier.IsValid();
}

APawn* AUWBall::GetCarrier() const
{
	return Carrier.Get();
}

APawn* AUWBall::GetLastTouchedBy() const
{
	return LastTouchedBy.Get();
}

void AUWBall::OnBallHit(UPrimitiveComponent* HitComp, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	FVector NormalImpulse, const FHitResult& Hit)
{
	if (!OtherActor)
	{
		return;
	}

	APawn* HitPawn = Cast<APawn>(OtherActor);
	if (!HitPawn)
	{
		return;
	}

	LastTouchedBy = HitPawn;

	// Contact kick — apply impulse based on pawn velocity
	if (bContactKick && HasAuthority() && BallMesh)
	{
		FVector PawnVelocity = HitPawn->GetVelocity();
		const float PawnSpeed = PawnVelocity.Size();

		if (PawnSpeed >= MinContactSpeed)
		{
			// Direction: from pawn center to ball center, with upward lift bias
			FVector KickDir = (GetActorLocation() - HitPawn->GetActorLocation()).GetSafeNormal();
			KickDir.Z += ContactLiftBias;
			KickDir.Normalize();

			const float ImpulseStrength = PawnSpeed * ContactForceMultiplier;
			BallMesh->AddImpulse(KickDir * ImpulseStrength, NAME_None, true);

			// Clamp ball speed
			FVector BallVel = BallMesh->GetPhysicsLinearVelocity();
			if (BallVel.SizeSquared() > MaxBallSpeed * MaxBallSpeed)
			{
				BallMesh->SetPhysicsLinearVelocity(BallVel.GetSafeNormal() * MaxBallSpeed);
			}

			OnBallKicked.Broadcast(HitPawn, KickDir);
			UE_LOG(LogUWObjects, Verbose, TEXT("Ball %s: Contact kick by %s (speed=%.0f, impulse=%.0f)"),
				*GetName(), *HitPawn->GetName(), PawnSpeed, ImpulseStrength);
		}
	}
}

void AUWBall::AttachToCarrier(APawn* InPawn)
{
	Carrier = InPawn;

	// Disable physics while carried
	if (BallMesh)
	{
		BallMesh->SetSimulatePhysics(false);
		BallMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AUWBall::DetachFromCarrier()
{
	// Restore carrier's walk speed if we throttled it
	if (Carrier.IsValid())
	{
		if (ACharacter* CarrierCharacter = Cast<ACharacter>(Carrier.Get()))
		{
			if (UCharacterMovementComponent* MoveComp = CarrierCharacter->GetCharacterMovement())
			{
				// Restore to default class value
				if (const ACharacter* DefaultCharacter = CarrierCharacter->GetClass()->GetDefaultObject<ACharacter>())
				{
					if (const UCharacterMovementComponent* DefaultMoveComp = DefaultCharacter->GetCharacterMovement())
					{
						MoveComp->MaxWalkSpeed = DefaultMoveComp->MaxWalkSpeed;
					}
				}
			}
		}
	}

	Carrier.Reset();

	// Re-enable physics
	if (BallMesh)
	{
		BallMesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		BallMesh->SetSimulatePhysics(true);
	}
}
