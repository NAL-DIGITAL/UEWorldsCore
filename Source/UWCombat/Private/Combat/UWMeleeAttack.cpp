// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWMeleeAttack.h"
#include "Interfaces/UWDamageable.h"
#include "Types/UWDamageTypes.h"
#include "Core/UWGameplayTags.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"

UUWMeleeAttack::UUWMeleeAttack()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWMeleeAttack::BeginPlay()
{
	Super::BeginPlay();

	// Default damage type if not configured
	if (!DamageType.IsValid())
	{
		DamageType = UWTags::Damage_Physical.GetTag();
	}

	// Default combo damage multipliers: 1.0, 1.25, 1.5
	if (ComboDamageMultipliers.Num() == 0)
	{
		ComboDamageMultipliers.Add(1.0f);
		ComboDamageMultipliers.Add(1.25f);
		ComboDamageMultipliers.Add(1.5f);
	}
}

void UUWMeleeAttack::StartAttack()
{
	const float CurrentTime = GetWorld()->GetTimeSeconds();
	const float AttackInterval = 1.0f / FMath::Max(AttackRate, 0.01f);

	// Enforce attack rate cooldown
	if ((CurrentTime - LastAttackTime) < AttackInterval)
	{
		return;
	}

	LastAttackTime = CurrentTime;

	PerformSwing();

	// Advance combo
	CurrentComboIndex = (CurrentComboIndex + 1) % ComboMaxCount;

	// Restart the combo reset timer
	GetWorld()->GetTimerManager().ClearTimer(ComboResetTimerHandle);
	GetWorld()->GetTimerManager().SetTimer(
		ComboResetTimerHandle, this, &UUWMeleeAttack::OnComboResetTimer,
		ComboResetTime, false);
}

void UUWMeleeAttack::ResetCombo()
{
	CurrentComboIndex = 0;
	GetWorld()->GetTimerManager().ClearTimer(ComboResetTimerHandle);
}

void UUWMeleeAttack::PerformSwing()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Determine sweep origin and direction
	FVector SweepStart;
	FVector SweepDirection;

	APawn* OwnerPawn = Cast<APawn>(Owner);
	AController* OwnerController = OwnerPawn ? OwnerPawn->GetController() : nullptr;

	if (OwnerController)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		OwnerController->GetPlayerViewPoint(ViewLocation, ViewRotation);
		SweepStart = ViewLocation;
		SweepDirection = ViewRotation.Vector();
	}
	else
	{
		SweepStart = Owner->GetActorLocation();
		SweepDirection = Owner->GetActorForwardVector();
	}

	FVector SweepEnd = SweepStart + SweepDirection * AttackRange;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(Owner);
	QueryParams.bTraceComplex = false;

	FCollisionShape SweepShape = FCollisionShape::MakeSphere(AttackRadius);

	TArray<FHitResult> HitResults;
	bool bHit = GetWorld()->SweepMultiByChannel(
		HitResults,
		SweepStart,
		SweepEnd,
		FQuat::Identity,
		ECC_Visibility,
		SweepShape,
		QueryParams);

	if (!bHit)
	{
		return;
	}

	const float DamageMultiplier = GetCurrentComboDamageMultiplier();
	const float FinalDamage = Damage * DamageMultiplier;

	TSet<AActor*> AlreadyHit;

	for (const FHitResult& Hit : HitResults)
	{
		AActor* HitActor = Hit.GetActor();
		if (!HitActor || AlreadyHit.Contains(HitActor))
		{
			continue;
		}

		AlreadyHit.Add(HitActor);

		// Apply damage via IUWDamageable
		if (HitActor->GetClass()->ImplementsInterface(UUWDamageable::StaticClass()))
		{
			FUWDamageContext Context;
			Context.Instigator = Owner;
			Context.DamageCauser = Owner;
			Context.BaseDamage = FinalDamage;
			Context.DamageType = DamageType;
			Context.HitBone = Hit.BoneName;
			Context.HitLocation = Hit.ImpactPoint;
			Context.HitNormal = Hit.ImpactNormal;

			IUWDamageable::Execute_ApplyDamage(HitActor, Context);
		}
		else
		{
			// Fallback to UE built-in damage

			UGameplayStatics::ApplyPointDamage(
				HitActor,
				FinalDamage,
				SweepDirection,
				Hit,
				OwnerController,
				Owner,
				nullptr);
		}

		// Apply knockback impulse
		if (KnockbackForce > 0.0f)
		{
			ACharacter* HitCharacter = Cast<ACharacter>(HitActor);
			if (HitCharacter && HitCharacter->GetCharacterMovement())
			{
				const FVector KnockbackDirection = (HitActor->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal();
				HitCharacter->GetCharacterMovement()->AddImpulse(KnockbackDirection * KnockbackForce, true);
			}
			else
			{
				// Try primitive component impulse for non-characters
				UPrimitiveComponent* HitPrimitive = Hit.GetComponent();
				if (HitPrimitive && HitPrimitive->IsSimulatingPhysics())
				{
					const FVector KnockbackDirection = (HitActor->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal();
					HitPrimitive->AddImpulse(KnockbackDirection * KnockbackForce, NAME_None, true);
				}
			}
		}

		// Broadcast events
		OnDamageDealt.Broadcast(HitActor, FinalDamage, DamageType, Owner);
		OnMeleeHit.Broadcast(HitActor, Hit, CurrentComboIndex);
		K2_OnMeleeHit(HitActor, Hit);
	}
}

void UUWMeleeAttack::OnComboResetTimer()
{
	CurrentComboIndex = 0;
}

float UUWMeleeAttack::GetCurrentComboDamageMultiplier() const
{
	if (ComboDamageMultipliers.IsValidIndex(CurrentComboIndex))
	{
		return ComboDamageMultipliers[CurrentComboIndex];
	}
	return 1.0f;
}
