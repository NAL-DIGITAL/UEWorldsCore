// Copyright NALWorlds Team. All Rights Reserved.

#include "Components/UWBoostComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Net/UnrealNetwork.h"

UUWBoostComponent::UUWBoostComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UUWBoostComponent::BeginPlay()
{
	Super::BeginPlay();
	CurrentBoost = StartingBoost;

	// Cache the default max speed
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			CachedDefaultMaxSpeed = MoveComp->MaxWalkSpeed;
		}
	}
}

void UUWBoostComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWBoostComponent, CurrentBoost);
	DOREPLIFETIME(UUWBoostComponent, bIsBoosting);
}

void UUWBoostComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bIsBoosting)
	{
		return;
	}

	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character)
	{
		return;
	}

	// Consume fuel
	const float PreviousBoost = CurrentBoost;
	CurrentBoost = FMath::Max(0.0f, CurrentBoost - BoostConsumptionRate * DeltaTime);

	if (CurrentBoost <= 0.0f)
	{
		StopBoost();
		OnBoostDepleted.Broadcast();
		return;
	}

	// Apply acceleration
	UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement();
	if (!MoveComp)
	{
		return;
	}

	// Raise max speed while boosting
	MoveComp->MaxWalkSpeed = FMath::Max(MoveComp->MaxWalkSpeed, BoostMaxSpeed);

	if (MoveComp->IsFalling())
	{
		// Aerial boost — thrust in the character's forward direction + upward
		const FVector Forward = Character->GetActorForwardVector();
		const FVector AerialForce = (Forward * BoostAcceleration + FVector::UpVector * AerialBoostForce) * DeltaTime;
		Character->LaunchCharacter(AerialForce, false, false);
	}
	else
	{
		// Ground boost — accelerate in movement direction
		const FVector MoveDir = MoveComp->Velocity.IsNearlyZero()
			? Character->GetActorForwardVector()
			: MoveComp->Velocity.GetSafeNormal();
		MoveComp->AddForce(MoveDir * BoostAcceleration * Character->GetCharacterMovement()->Mass);
	}

	if (FMath::Abs(CurrentBoost - PreviousBoost) > KINDA_SMALL_NUMBER)
	{
		OnBoostChanged.Broadcast(GetBoostPercent());
	}
}

void UUWBoostComponent::StartBoost()
{
	if (bIsBoosting || CurrentBoost <= 0.0f)
	{
		return;
	}

	bIsBoosting = true;

	// Cache current speed for restoration
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			CachedDefaultMaxSpeed = MoveComp->MaxWalkSpeed;
		}
	}
}

void UUWBoostComponent::StopBoost()
{
	if (!bIsBoosting)
	{
		return;
	}

	bIsBoosting = false;

	// Restore original max speed
	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		if (UCharacterMovementComponent* MoveComp = Character->GetCharacterMovement())
		{
			MoveComp->MaxWalkSpeed = CachedDefaultMaxSpeed;
		}
	}
}

void UUWBoostComponent::AddBoost(float Amount)
{
	const float OldBoost = CurrentBoost;
	CurrentBoost = FMath::Clamp(CurrentBoost + Amount, 0.0f, MaxBoost);

	if (!FMath::IsNearlyEqual(OldBoost, CurrentBoost))
	{
		OnBoostChanged.Broadcast(GetBoostPercent());
	}
}

void UUWBoostComponent::FillBoost()
{
	AddBoost(MaxBoost);
}

float UUWBoostComponent::GetBoostPercent() const
{
	return MaxBoost > 0.0f ? CurrentBoost / MaxBoost : 0.0f;
}
