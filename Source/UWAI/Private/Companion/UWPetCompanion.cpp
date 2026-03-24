// Copyright NALWorlds Team. All Rights Reserved.

#include "Companion/UWPetCompanion.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Perception/AIPerceptionComponent.h"
#include "GameFramework/Character.h"
#include "Engine/DamageEvents.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"
#include "UWAI.h"

AUWPetCompanion::AUWPetCompanion()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;

	CapsuleComp = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleComp"));
	RootComponent = CapsuleComp;
	CapsuleComp->SetCapsuleHalfHeight(40.0f);
	CapsuleComp->SetCapsuleRadius(30.0f);
	CapsuleComp->SetCollisionProfileName(TEXT("Pawn"));

	PetMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("PetMesh"));
	PetMesh->SetupAttachment(CapsuleComp);
	PetMesh->SetRelativeLocation(FVector(0.0f, 0.0f, -40.0f));

	PerceptionComp = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("PerceptionComp"));
}

void AUWPetCompanion::BeginPlay()
{
	Super::BeginPlay();
}

void AUWPetCompanion::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority())
	{
		return;
	}

	// Update happiness over time
	UpdateHappiness(DeltaTime);

	// Check leash distance
	CheckLeashDistance();

	// Update behavior
	switch (CurrentBehavior)
	{
	case EUWPetBehavior::Following:
		UpdateFollowing(DeltaTime);
		break;

	case EUWPetBehavior::Attacking:
		UpdateAttacking(DeltaTime);
		break;

	case EUWPetBehavior::Fetching:
		UpdateFetching(DeltaTime);
		break;

	case EUWPetBehavior::Returning:
		UpdateReturning(DeltaTime);
		break;

	case EUWPetBehavior::Idle:
		// Do nothing, wait for commands
		break;
	}
}

void AUWPetCompanion::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPetCompanion, PetName);
	DOREPLIFETIME(AUWPetCompanion, OwnerActor);
	DOREPLIFETIME(AUWPetCompanion, CurrentBehavior);
	DOREPLIFETIME(AUWPetCompanion, Happiness);
	DOREPLIFETIME(AUWPetCompanion, AttackTarget);
}

void AUWPetCompanion::SetPetOwner(AActor* NewOwner)
{
	if (!HasAuthority())
	{
		return;
	}

	OwnerActor = NewOwner;
	if (NewOwner)
	{
		SetBehavior(EUWPetBehavior::Following);
	}
	else
	{
		SetBehavior(EUWPetBehavior::Idle);
	}

	UE_LOG(LogUWAI, Verbose, TEXT("PetCompanion %s: Owner set to %s"),
		*GetName(), NewOwner ? *NewOwner->GetName() : TEXT("NULL"));
}

void AUWPetCompanion::CommandFollow()
{
	if (!HasAuthority())
	{
		return;
	}

	AttackTarget = nullptr;
	FetchTarget = nullptr;
	SetBehavior(EUWPetBehavior::Following);
}

void AUWPetCompanion::CommandStay()
{
	if (!HasAuthority())
	{
		return;
	}

	AttackTarget = nullptr;
	FetchTarget = nullptr;
	SetBehavior(EUWPetBehavior::Idle);
}

void AUWPetCompanion::CommandAttack(AActor* Target)
{
	if (!HasAuthority() || !bCanAttack)
	{
		return;
	}

	if (!IsValid(Target))
	{
		return;
	}

	AttackTarget = Target;
	SetBehavior(EUWPetBehavior::Attacking, Target);

	UE_LOG(LogUWAI, Verbose, TEXT("PetCompanion %s: Attacking %s"),
		*GetName(), *Target->GetName());
}

void AUWPetCompanion::CommandFetch(AActor* Item)
{
	if (!HasAuthority() || !bCanFetch)
	{
		return;
	}

	if (!IsValid(Item))
	{
		return;
	}

	FetchTarget = Item;
	SetBehavior(EUWPetBehavior::Fetching, Item);

	UE_LOG(LogUWAI, Verbose, TEXT("PetCompanion %s: Fetching %s"),
		*GetName(), *Item->GetName());
}

void AUWPetCompanion::Pet()
{
	Happiness = FMath::Clamp(Happiness + 15.0f, 0.0f, 100.0f);

	UE_LOG(LogUWAI, Verbose, TEXT("PetCompanion %s: Petted! Happiness: %.0f"),
		*GetName(), Happiness);
}

void AUWPetCompanion::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Follow")))
	{
		CommandFollow();
	}
	else if (SignalName == FName(TEXT("Stay")))
	{
		CommandStay();
	}
	else if (SignalName == FName(TEXT("Attack")) && Payload.RelatedActor)
	{
		CommandAttack(Payload.RelatedActor);
	}
	else if (SignalName == FName(TEXT("Fetch")) && Payload.RelatedActor)
	{
		CommandFetch(Payload.RelatedActor);
	}
}

void AUWPetCompanion::Reset()
{
	Super::Reset();

	AttackTarget = nullptr;
	FetchTarget = nullptr;
	Happiness = 75.0f;
	SetBehavior(EUWPetBehavior::Idle);
}

void AUWPetCompanion::OnRep_OwnerActor()
{
	// Client-side update
}

void AUWPetCompanion::OnRep_CurrentBehavior()
{
	K2_OnBehaviorChanged(CurrentBehavior);
}

void AUWPetCompanion::OnRep_Happiness()
{
	// Client-side happiness update (can drive UI or animations)
}

void AUWPetCompanion::SetBehavior(EUWPetBehavior NewBehavior, AActor* Target)
{
	if (CurrentBehavior == NewBehavior)
	{
		return;
	}

	CurrentBehavior = NewBehavior;
	K2_OnBehaviorChanged(NewBehavior);
	K2_OnPetAction(NewBehavior, Target);

	OnPetAction.Broadcast(this, NewBehavior, Target);
	SendPetActionSignal(NewBehavior, Target);
}

void AUWPetCompanion::UpdateFollowing(float DeltaTime)
{
	if (!IsValid(OwnerActor))
	{
		SetBehavior(EUWPetBehavior::Idle);
		return;
	}

	const FVector OwnerLoc = OwnerActor->GetActorLocation();
	const float DistToOwner = FVector::Dist(GetActorLocation(), OwnerLoc);

	if (DistToOwner <= FollowDistance)
	{
		// Close enough, just face the owner
		const FVector ToOwner = (OwnerLoc - GetActorLocation()).GetSafeNormal2D();
		if (!ToOwner.IsNearlyZero())
		{
			SetActorRotation(ToOwner.Rotation());
		}
		return;
	}

	// Determine speed: sprint if far away
	const float Speed = (DistToOwner > FollowDistance * 3.0f) ? SprintSpeed : FollowSpeed;

	// Move toward a point FollowDistance away from the owner
	const FVector ToOwnerDir = (OwnerLoc - GetActorLocation()).GetSafeNormal();
	const FVector TargetPos = OwnerLoc - ToOwnerDir * FollowDistance;
	MoveToward(TargetPos, Speed, DeltaTime);
}

void AUWPetCompanion::UpdateAttacking(float DeltaTime)
{
	if (!IsValid(AttackTarget) || !bCanAttack)
	{
		// Target lost, return to following
		AttackTarget = nullptr;
		CommandFollow();
		return;
	}

	// Check if target is dead
	if (AttackTarget->IsActorBeingDestroyed())
	{
		AttackTarget = nullptr;
		CommandFollow();
		return;
	}

	const float DistToTarget = FVector::Dist(GetActorLocation(), AttackTarget->GetActorLocation());

	if (DistToTarget > AttackRange)
	{
		// Move toward target
		MoveToward(AttackTarget->GetActorLocation(), SprintSpeed, DeltaTime);
	}
	else
	{
		// In range, attack
		TimeSinceLastAttack += DeltaTime;
		const float AttackInterval = 1.0f / FMath::Max(AttackRate, 0.01f);

		if (TimeSinceLastAttack >= AttackInterval)
		{
			PerformAttack();
		}

		// Face target
		const FVector ToTarget = (AttackTarget->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!ToTarget.IsNearlyZero())
		{
			SetActorRotation(ToTarget.Rotation());
		}
	}
}

void AUWPetCompanion::UpdateFetching(float DeltaTime)
{
	if (!IsValid(FetchTarget))
	{
		CommandFollow();
		return;
	}

	const float DistToItem = FVector::Dist(GetActorLocation(), FetchTarget->GetActorLocation());

	if (DistToItem <= 100.0f)
	{
		// Picked up the item - attach it and return to owner
		FetchTarget->AttachToActor(this, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
		SetBehavior(EUWPetBehavior::Returning, FetchTarget);
		return;
	}

	MoveToward(FetchTarget->GetActorLocation(), SprintSpeed, DeltaTime);
}

void AUWPetCompanion::UpdateReturning(float DeltaTime)
{
	if (!IsValid(OwnerActor))
	{
		SetBehavior(EUWPetBehavior::Idle);
		return;
	}

	const float DistToOwner = FVector::Dist(GetActorLocation(), OwnerActor->GetActorLocation());

	if (DistToOwner <= FollowDistance + 50.0f)
	{
		// Delivered! Detach the item near the owner
		if (IsValid(FetchTarget))
		{
			FetchTarget->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			FetchTarget->SetActorLocation(OwnerActor->GetActorLocation() + FVector(50.0f, 0.0f, 0.0f));

			UE_LOG(LogUWAI, Verbose, TEXT("PetCompanion %s: Delivered %s to owner"),
				*GetName(), *FetchTarget->GetName());

			FetchTarget = nullptr;
		}

		// Boost happiness for completing a fetch
		Happiness = FMath::Clamp(Happiness + 5.0f, 0.0f, 100.0f);
		CommandFollow();
		return;
	}

	MoveToward(OwnerActor->GetActorLocation(), FollowSpeed, DeltaTime);
}

void AUWPetCompanion::MoveToward(const FVector& TargetLocation, float Speed, float DeltaTime)
{
	const FVector CurrentLoc = GetActorLocation();
	const FVector Direction = (TargetLocation - CurrentLoc).GetSafeNormal();

	if (Direction.IsNearlyZero())
	{
		return;
	}

	const FVector NewLocation = CurrentLoc + Direction * Speed * DeltaTime;
	SetActorLocation(NewLocation, true); // Sweep for collision

	// Face movement direction
	SetActorRotation(Direction.Rotation());
}

bool AUWPetCompanion::IsNearLocation(const FVector& Location, float Threshold) const
{
	return FVector::Dist(GetActorLocation(), Location) <= Threshold;
}

void AUWPetCompanion::PerformAttack()
{
	if (!IsValid(AttackTarget))
	{
		return;
	}

	TimeSinceLastAttack = 0.0f;

	FDamageEvent DamageEvent;
	AttackTarget->TakeDamage(AttackDamage, DamageEvent, nullptr, this);

	SendPetActionSignal(EUWPetBehavior::Attacking, AttackTarget);

	UE_LOG(LogUWAI, Verbose, TEXT("PetCompanion %s: Attacked %s for %.1f damage"),
		*GetName(), *AttackTarget->GetName(), AttackDamage);
}

void AUWPetCompanion::SendPetActionSignal(EUWPetBehavior Behavior, AActor* Target)
{
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("PetAction"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(Behavior);
	Payload.RelatedActor = Target;
	SendSignal(FName(TEXT("PetAction")), Payload);
}

void AUWPetCompanion::UpdateHappiness(float DeltaTime)
{
	// Happiness slowly decays over time
	const float DecayRate = 0.5f; // per minute
	Happiness = FMath::Clamp(Happiness - (DecayRate / 60.0f) * DeltaTime, 0.0f, 100.0f);

	// Following the owner maintains happiness
	if (CurrentBehavior == EUWPetBehavior::Following && IsValid(OwnerActor))
	{
		const float FollowBonusRate = 0.3f; // per minute
		Happiness = FMath::Clamp(Happiness + (FollowBonusRate / 60.0f) * DeltaTime, 0.0f, 100.0f);
	}
}

void AUWPetCompanion::CheckLeashDistance()
{
	if (!IsValid(OwnerActor))
	{
		return;
	}

	const float DistToOwner = FVector::Dist(GetActorLocation(), OwnerActor->GetActorLocation());

	if (DistToOwner > MaxLeashDistance)
	{
		// Teleport to owner
		const FVector OwnerLoc = OwnerActor->GetActorLocation();
		const FVector BehindOwner = OwnerLoc - OwnerActor->GetActorForwardVector() * FollowDistance;
		SetActorLocation(BehindOwner);

		// Cancel any current task
		AttackTarget = nullptr;
		FetchTarget = nullptr;
		SetBehavior(EUWPetBehavior::Following);

		UE_LOG(LogUWAI, Verbose, TEXT("PetCompanion %s: Teleported to owner (leash distance exceeded)"),
			*GetName());
	}
}
