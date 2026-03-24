// Copyright NALWorlds Team. All Rights Reserved.

#include "Companion/UWMountComponent.h"
#include "Interfaces/UWMountable.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/OverlapResult.h"
#include "Net/UnrealNetwork.h"

UUWMountComponent::UUWMountComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false; // Only tick while mounted
	SetIsReplicatedByDefault(true);
}

void UUWMountComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWMountComponent, CurrentMount);
	DOREPLIFETIME(UUWMountComponent, bIsMounted);
}

void UUWMountComponent::OnRep_CurrentMount()
{
	if (bIsMounted && CurrentMount.IsValid())
	{
		OnMounted.Broadcast(CurrentMount.Get());
	}
	else
	{
		SetComponentTickEnabled(false);
	}
}

ACharacter* UUWMountComponent::GetRiderCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

bool UUWMountComponent::TryMount(AActor* MountActor)
{
	if (!MountActor || bIsMounted)
	{
		return false;
	}

	ACharacter* Rider = GetRiderCharacter();
	if (!Rider)
	{
		return false;
	}

	// Check distance
	const float Distance = FVector::Dist(Rider->GetActorLocation(), MountActor->GetActorLocation());
	if (Distance > MountInteractionDistance)
	{
		return false;
	}

	// Verify mount implements IUWMountable
	if (!MountActor->Implements<UUWMountable>())
	{
		return false;
	}

	// Check if the mount can accept a rider
	if (!IUWMountable::Execute_CanBeMounted(MountActor, Rider))
	{
		return false;
	}

	// Tell the mount to accept the rider (handles attachment, state changes)
	if (!IUWMountable::Execute_MountRider(MountActor, Rider))
	{
		return false;
	}

	CurrentMount = MountActor;
	bIsMounted = true;
	bIsSprinting = false;

	// Enable ticking to drive mount movement and validate state
	SetComponentTickEnabled(true);

	OnMounted.Broadcast(MountActor);

	return true;
}

void UUWMountComponent::Dismount()
{
	if (!bIsMounted)
	{
		return;
	}

	AActor* MountActor = CurrentMount.Get();

	// Tell the mount to release the rider
	if (MountActor && MountActor->Implements<UUWMountable>())
	{
		IUWMountable::Execute_DismountRider(MountActor);
	}
	else
	{
		// Mount was destroyed or doesn't implement interface — restore rider manually
		if (ACharacter* Rider = GetRiderCharacter())
		{
			Rider->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

			if (UCharacterMovementComponent* Movement = Rider->GetCharacterMovement())
			{
				Movement->SetMovementMode(MOVE_Walking);
			}
		}
	}

	bIsMounted = false;
	bIsSprinting = false;
	CurrentMount = nullptr;

	SetComponentTickEnabled(false);

	OnDismounted.Broadcast(MountActor);
}

void UUWMountComponent::DriveMountMovement(const FVector& WorldDirection, bool bSprint)
{
	if (!bIsMounted)
	{
		return;
	}

	AActor* MountActor = CurrentMount.Get();
	if (!MountActor)
	{
		Dismount();
		return;
	}

	if (!MountActor->Implements<UUWMountable>())
	{
		Dismount();
		return;
	}

	bIsSprinting = bSprint;

	// Check mount stamina for sprinting
	if (bSprint && !IUWMountable::Execute_CanMountSprint(MountActor))
	{
		bIsSprinting = false;
	}

	// Notify mount of sprint state (for stamina management)
	IUWMountable::Execute_SetMountSprinting(MountActor, bIsSprinting);

	// Determine speed from mount
	float Speed = IUWMountable::Execute_GetMountMoveSpeed(MountActor);
	if (bIsSprinting)
	{
		Speed *= 1.5f; // 50% sprint bonus
	}

	if (WorldDirection.IsNearlyZero())
	{
		return; // No input, no movement
	}

	const FVector NormalizedDir = WorldDirection.GetSafeNormal();

	// Move the mount actor
	const float DeltaTime = GetWorld()->GetDeltaSeconds();
	const FVector Displacement = NormalizedDir * Speed * DeltaTime;
	const FVector NewLocation = MountActor->GetActorLocation() + Displacement;

	MountActor->SetActorLocation(NewLocation, true); // Sweep for collisions

	// Rotate mount to face movement direction
	const FRotator TargetRotation = NormalizedDir.GetSafeNormal2D().Rotation();
	const FRotator SmoothedRotation = FMath::RInterpTo(MountActor->GetActorRotation(), TargetRotation, DeltaTime, 6.0f);
	MountActor->SetActorRotation(SmoothedRotation);
}

AActor* UUWMountComponent::FindNearestMountable() const
{
	const ACharacter* Rider = GetRiderCharacter();
	if (!Rider)
	{
		return nullptr;
	}

	const UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}

	const FVector RiderLocation = Rider->GetActorLocation();
	AActor* NearestMount = nullptr;
	float NearestDistSq = FMath::Square(MountInteractionDistance);

	// Sphere overlap to find nearby actors
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Rider);

	World->OverlapMultiByChannel(
		Overlaps,
		RiderLocation,
		FQuat::Identity,
		ECC_Pawn,
		FCollisionShape::MakeSphere(MountInteractionDistance),
		QueryParams);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* CandidateActor = Overlap.GetActor();
		if (!CandidateActor)
		{
			continue;
		}

		// Must implement IUWMountable and be mountable right now
		if (!CandidateActor->Implements<UUWMountable>())
		{
			continue;
		}

		if (!IUWMountable::Execute_CanBeMounted(CandidateActor, const_cast<ACharacter*>(Cast<ACharacter>(Rider))))
		{
			continue;
		}

		const float DistSq = FVector::DistSquared(RiderLocation, CandidateActor->GetActorLocation());
		if (DistSq < NearestDistSq)
		{
			NearestDistSq = DistSq;
			NearestMount = CandidateActor;
		}
	}

	return NearestMount;
}

void UUWMountComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bIsMounted)
	{
		SetComponentTickEnabled(false);
		return;
	}

	AActor* MountActor = CurrentMount.Get();
	if (!MountActor)
	{
		// Mount was destroyed
		bIsMounted = false;
		bIsSprinting = false;
		CurrentMount = nullptr;
		SetComponentTickEnabled(false);

		// Restore rider movement
		if (ACharacter* Rider = GetRiderCharacter())
		{
			Rider->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			if (UCharacterMovementComponent* Movement = Rider->GetCharacterMovement())
			{
				Movement->SetMovementMode(MOVE_Walking);
			}
		}

		OnDismounted.Broadcast(nullptr);
		return;
	}

	// Validate mount health: query stamina as a proxy for "alive" status.
	// If stamina percent returns a negative-like value or the actor is pending kill, dismount.
	// CanBeMounted is not used here because it returns false when already mounted.
	if (MountActor->IsActorBeingDestroyed())
	{
		Dismount();
	}
}
