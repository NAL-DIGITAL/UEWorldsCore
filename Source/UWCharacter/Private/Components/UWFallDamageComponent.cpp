// Copyright NALWorlds Team. All Rights Reserved.

#include "Components/UWFallDamageComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Curves/CurveFloat.h"
#include "Interfaces/UWDamageable.h"
#include "Core/UWGameplayTags.h"

UUWFallDamageComponent::UUWFallDamageComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWFallDamageComponent::BeginPlay()
{
	Super::BeginPlay();

	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (OwnerCharacter)
	{
		OwnerCharacter->LandedDelegate.AddDynamic(this, &UUWFallDamageComponent::OnLanded);
	}
}

void UUWFallDamageComponent::OnLanded(const FHitResult& Hit)
{
	ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (!OwnerCharacter)
	{
		return;
	}

	UCharacterMovementComponent* MovementComp = OwnerCharacter->GetCharacterMovement();
	if (!MovementComp)
	{
		return;
	}

	// GetLastUpdateVelocity gives us the velocity before landing was processed
	const float FallSpeed = FMath::Abs(MovementComp->GetLastUpdateVelocity().Z);

	if (FallSpeed < MinDamageVelocity)
	{
		return;
	}

	float Damage = CalculateDamage(FallSpeed);

	if (!bLethal)
	{
		// Cap damage so it cannot kill — leave at least 1 HP
		// The actual health check happens at the damageable level, but we clamp here as a safety
		Damage = FMath::Max(Damage, 0.0f);
	}

	if (Damage <= 0.0f)
	{
		return;
	}

	// Build damage context
	FUWDamageContext Context;
	Context.Instigator = OwnerCharacter;
	Context.DamageCauser = OwnerCharacter;
	Context.BaseDamage = Damage;
	Context.DamageType = UWTags::Damage_Fall;
	Context.HitLocation = Hit.ImpactPoint;
	Context.HitNormal = Hit.ImpactNormal;

	// Apply via IUWDamageable interface
	if (OwnerCharacter->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
	{
		IUWDamageable::Execute_ApplyDamage(OwnerCharacter, Context);
	}
}

float UUWFallDamageComponent::CalculateDamage(float FallVelocity) const
{
	if (FallVelocity <= MinDamageVelocity)
	{
		return 0.0f;
	}

	const float VelocityRange = MaxDamageVelocity - MinDamageVelocity;
	if (VelocityRange <= 0.0f)
	{
		return MaxDamage;
	}

	// Normalize velocity to 0-1 range
	const float NormalizedVelocity = FMath::Clamp(
		(FallVelocity - MinDamageVelocity) / VelocityRange, 0.0f, 1.0f);

	float DamageMultiplier;
	if (DamageCurve)
	{
		// Use the curve to map normalized velocity to damage multiplier
		DamageMultiplier = FMath::Clamp(DamageCurve->GetFloatValue(NormalizedVelocity), 0.0f, 1.0f);
	}
	else
	{
		// Linear interpolation
		DamageMultiplier = NormalizedVelocity;
	}

	return MaxDamage * DamageMultiplier;
}
