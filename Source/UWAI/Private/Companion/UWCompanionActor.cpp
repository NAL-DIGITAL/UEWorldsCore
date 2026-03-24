// Copyright NALWorlds Team. All Rights Reserved.

#include "Companion/UWCompanionActor.h"
#include "Companion/UWCompanionComponent.h"

AUWCompanionActor::AUWCompanionActor()
{
	PrimaryActorTick.bCanEverTick = false; // Ticking is handled by UWCompanionComponent

	CompanionComponent = CreateDefaultSubobject<UUWCompanionComponent>(TEXT("CompanionComponent"));
}

bool AUWCompanionActor::CanBeMounted_Implementation(ACharacter* Rider) const
{
	if (!CompanionComponent)
	{
		return false;
	}

	// Must be mountable, alive, and not already mounted
	return CompanionComponent->Definition.bMountable
		&& CompanionComponent->IsAlive()
		&& !CompanionComponent->IsMounted()
		&& !CompanionComponent->IsWild();
}

bool AUWCompanionActor::MountRider_Implementation(ACharacter* Rider)
{
	if (!CompanionComponent)
	{
		return false;
	}

	return CompanionComponent->Mount(Rider);
}

void AUWCompanionActor::DismountRider_Implementation()
{
	if (CompanionComponent)
	{
		CompanionComponent->Dismount();
	}
}

float AUWCompanionActor::GetMountMoveSpeed_Implementation() const
{
	if (!CompanionComponent)
	{
		return 600.0f;
	}
	return CompanionComponent->Definition.MountMoveSpeed;
}

float AUWCompanionActor::GetMountStaminaPercent_Implementation() const
{
	if (!CompanionComponent)
	{
		return 1.0f;
	}
	return CompanionComponent->Stats.GetStaminaPercent();
}

bool AUWCompanionActor::CanMountSprint_Implementation() const
{
	if (!CompanionComponent)
	{
		return false;
	}
	return CompanionComponent->Stats.StaminaCurrent > 0.0f;
}

void AUWCompanionActor::SetMountSprinting_Implementation(bool bSprinting)
{
	if (CompanionComponent)
	{
		CompanionComponent->SetMountSprinting(bSprinting);
	}
}
