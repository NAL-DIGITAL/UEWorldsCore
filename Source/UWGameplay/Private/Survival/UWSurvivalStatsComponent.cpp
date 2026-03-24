// Copyright NALWorlds Team. All Rights Reserved.

#include "Survival/UWSurvivalStatsComponent.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "GameFramework/Actor.h"
#include "GameFramework/DamageType.h"
#include "Engine/DamageEvents.h"

UUWSurvivalStatsComponent::UUWSurvivalStatsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);

	// Default hunger stat
	Hunger.Current = 100.0f;
	Hunger.Max = 100.0f;
	Hunger.DecayRate = 0.5f;
	Hunger.CriticalThreshold = 10.0f;

	// Default thirst stat
	Thirst.Current = 100.0f;
	Thirst.Max = 100.0f;
	Thirst.DecayRate = 0.8f;
	Thirst.CriticalThreshold = 10.0f;

	// Default oxygen
	MaxOxygen = 100.0f;
	CurrentOxygen = 100.0f;
	OxygenDrainRate = 2.0f;
	OxygenRecoveryRate = 10.0f;
	DrowningDamageRate = 10.0f;
}

void UUWSurvivalStatsComponent::BeginPlay()
{
	Super::BeginPlay();

	// Sync replicated values
	ReplicatedHunger = Hunger.Current;
	ReplicatedThirst = Thirst.Current;
	PrevHunger = Hunger.Current;
	PrevThirst = Thirst.Current;
	PrevTemperature = CurrentTemperature;
	PrevOxygen = CurrentOxygen;

	// Start the periodic stat update timer (server-only)
	if (GetOwnerRole() == ROLE_Authority)
	{
		GetWorld()->GetTimerManager().SetTimer(
			UpdateTimerHandle,
			this,
			&UUWSurvivalStatsComponent::UpdateStats,
			UpdateInterval,
			true
		);
	}
}

void UUWSurvivalStatsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}

	Super::EndPlay(EndPlayReason);
}

void UUWSurvivalStatsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(UUWSurvivalStatsComponent, ReplicatedHunger);
	DOREPLIFETIME(UUWSurvivalStatsComponent, ReplicatedThirst);
	DOREPLIFETIME(UUWSurvivalStatsComponent, CurrentTemperature);
	DOREPLIFETIME(UUWSurvivalStatsComponent, CurrentOxygen);
}

void UUWSurvivalStatsComponent::ModifyHunger(float Amount)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	const float OldHunger = Hunger.Current;
	Hunger.Current = FMath::Clamp(Hunger.Current + Amount, 0.0f, Hunger.Max);
	ReplicatedHunger = Hunger.Current;

	if (!FMath::IsNearlyEqual(OldHunger, Hunger.Current, 0.01f))
	{
		OnHungerChanged.Broadcast(Hunger.Current, OldHunger);

		// Check critical transition
		if (Hunger.IsCritical() && !bHungerCriticalFired)
		{
			bHungerCriticalFired = true;
			OnStatCritical.Broadcast(EUWSurvivalStatType::Hunger);
		}
		else if (!Hunger.IsCritical())
		{
			bHungerCriticalFired = false;
		}
	}
}

void UUWSurvivalStatsComponent::ModifyThirst(float Amount)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	const float OldThirst = Thirst.Current;
	Thirst.Current = FMath::Clamp(Thirst.Current + Amount, 0.0f, Thirst.Max);
	ReplicatedThirst = Thirst.Current;

	if (!FMath::IsNearlyEqual(OldThirst, Thirst.Current, 0.01f))
	{
		OnThirstChanged.Broadcast(Thirst.Current, OldThirst);

		if (Thirst.IsCritical() && !bThirstCriticalFired)
		{
			bThirstCriticalFired = true;
			OnStatCritical.Broadcast(EUWSurvivalStatType::Thirst);
		}
		else if (!Thirst.IsCritical())
		{
			bThirstCriticalFired = false;
		}
	}
}

void UUWSurvivalStatsComponent::SetTemperature(float NewTemperature)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	const float OldTemp = CurrentTemperature;
	CurrentTemperature = FMath::Clamp(NewTemperature, MinTemperature, MaxTemperature);

	if (!FMath::IsNearlyEqual(OldTemp, CurrentTemperature, 0.1f))
	{
		OnTemperatureChanged.Broadcast(CurrentTemperature, OldTemp);

		const bool bExtremeTemp = (CurrentTemperature < ComfortTempMin) || (CurrentTemperature > ComfortTempMax);
		if (bExtremeTemp && !bTemperatureCriticalFired)
		{
			bTemperatureCriticalFired = true;
			OnStatCritical.Broadcast(EUWSurvivalStatType::Temperature);
		}
		else if (!bExtremeTemp)
		{
			bTemperatureCriticalFired = false;
		}
	}
}

float UUWSurvivalStatsComponent::GetHunger() const
{
	return Hunger.Current;
}

float UUWSurvivalStatsComponent::GetThirst() const
{
	return Thirst.Current;
}

float UUWSurvivalStatsComponent::GetTemperature() const
{
	return CurrentTemperature;
}

float UUWSurvivalStatsComponent::GetHungerPercent() const
{
	return Hunger.GetPercent();
}

float UUWSurvivalStatsComponent::GetThirstPercent() const
{
	return Thirst.GetPercent();
}

bool UUWSurvivalStatsComponent::IsHungry() const
{
	return Hunger.IsCritical();
}

bool UUWSurvivalStatsComponent::IsThirsty() const
{
	return Thirst.IsCritical();
}

bool UUWSurvivalStatsComponent::IsFreezing() const
{
	return CurrentTemperature < ComfortTempMin;
}

bool UUWSurvivalStatsComponent::IsOverheating() const
{
	return CurrentTemperature > ComfortTempMax;
}

void UUWSurvivalStatsComponent::ConsumeFood(float NutritionValue)
{
	if (NutritionValue > 0.0f)
	{
		ModifyHunger(NutritionValue);
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWSurvivalStats: %s consumed food (+%.1f hunger)"),
			*GetOwner()->GetName(), NutritionValue);
	}
}

void UUWSurvivalStatsComponent::ConsumeWater(float HydrationValue)
{
	if (HydrationValue > 0.0f)
	{
		ModifyThirst(HydrationValue);
		UE_LOG(LogUWGameplay, Verbose, TEXT("UWSurvivalStats: %s consumed water (+%.1f thirst)"),
			*GetOwner()->GetName(), HydrationValue);
	}
}

void UUWSurvivalStatsComponent::UpdateStats()
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	// Decay hunger over time
	if (Hunger.DecayRate > 0.0f)
	{
		ModifyHunger(-Hunger.DecayRate * UpdateInterval);
	}

	// Decay thirst over time
	if (Thirst.DecayRate > 0.0f)
	{
		ModifyThirst(-Thirst.DecayRate * UpdateInterval);
	}

	// Apply damage for critical states
	if (bApplyEffectsWhenCritical)
	{
		// Starvation damage
		if (Hunger.IsCritical() && Hunger.Current <= 0.0f)
		{
			const float Damage = HungerDamageRate * UpdateInterval;
			ApplyEnvironmentDamage(Damage);
			OnStarvationDamage.Broadcast(Damage);
		}

		// Dehydration damage
		if (Thirst.IsCritical() && Thirst.Current <= 0.0f)
		{
			const float Damage = ThirstDamageRate * UpdateInterval;
			ApplyEnvironmentDamage(Damage);
			OnDehydrationDamage.Broadcast(Damage);
		}

		// Drowning damage (oxygen depleted)
		if (bIsDrowning && DrowningDamageRate > 0.0f)
		{
			const float Damage = DrowningDamageRate * UpdateInterval;
			ApplyEnvironmentDamage(Damage);
			OnDrowningDamage.Broadcast(Damage);
		}

		// Temperature damage
		if (CurrentTemperature < ComfortTempMin)
		{
			// Damage scales with how far below comfort zone
			const float Severity = FMath::Clamp(
				(ComfortTempMin - CurrentTemperature) / (ComfortTempMin - MinTemperature),
				0.0f, 1.0f
			);
			const float Damage = TemperatureDamageRate * Severity * UpdateInterval;
			if (Damage > 0.01f)
			{
				ApplyEnvironmentDamage(Damage);
			}
		}
		else if (CurrentTemperature > ComfortTempMax)
		{
			const float Severity = FMath::Clamp(
				(CurrentTemperature - ComfortTempMax) / (MaxTemperature - ComfortTempMax),
				0.0f, 1.0f
			);
			const float Damage = TemperatureDamageRate * Severity * UpdateInterval;
			if (Damage > 0.01f)
			{
				ApplyEnvironmentDamage(Damage);
			}
		}
	}
}

// ========== Oxygen ==========

void UUWSurvivalStatsComponent::DrainOxygen(float Amount)
{
	if (GetOwnerRole() != ROLE_Authority || Amount <= 0.0f)
	{
		return;
	}

	const float OldOxygen = CurrentOxygen;
	CurrentOxygen = FMath::Clamp(CurrentOxygen - Amount, 0.0f, MaxOxygen);

	if (!FMath::IsNearlyEqual(OldOxygen, CurrentOxygen, 0.01f))
	{
		OnOxygenChanged.Broadcast(CurrentOxygen, OldOxygen);

		// Check for drowning transition
		if (CurrentOxygen <= 0.0f && !bIsDrowning)
		{
			bIsDrowning = true;
			OnDrowningStarted.Broadcast();
			OnStatCritical.Broadcast(EUWSurvivalStatType::Oxygen);

			UE_LOG(LogUWGameplay, Log, TEXT("UWSurvivalStats: %s started drowning"),
				GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"));
		}
	}
}

void UUWSurvivalStatsComponent::RecoverOxygen(float Amount)
{
	if (GetOwnerRole() != ROLE_Authority || Amount <= 0.0f)
	{
		return;
	}

	const float OldOxygen = CurrentOxygen;
	CurrentOxygen = FMath::Clamp(CurrentOxygen + Amount, 0.0f, MaxOxygen);

	if (!FMath::IsNearlyEqual(OldOxygen, CurrentOxygen, 0.01f))
	{
		OnOxygenChanged.Broadcast(CurrentOxygen, OldOxygen);

		// Check for drowning recovery
		if (CurrentOxygen > 0.0f && bIsDrowning)
		{
			bIsDrowning = false;
			OnDrowningEnded.Broadcast();

			UE_LOG(LogUWGameplay, Log, TEXT("UWSurvivalStats: %s stopped drowning"),
				GetOwner() ? *GetOwner()->GetName() : TEXT("Unknown"));
		}
	}
}

float UUWSurvivalStatsComponent::GetOxygen() const
{
	return CurrentOxygen;
}

float UUWSurvivalStatsComponent::GetOxygenPercent() const
{
	return (MaxOxygen > 0.0f) ? FMath::Clamp(CurrentOxygen / MaxOxygen, 0.0f, 1.0f) : 0.0f;
}

bool UUWSurvivalStatsComponent::IsDrowning() const
{
	return bIsDrowning;
}

void UUWSurvivalStatsComponent::ApplyEnvironmentDamage(float DamageAmount)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Use TakeDamage to integrate with existing health systems
	FDamageEvent DamageEvent;
	Owner->TakeDamage(DamageAmount, DamageEvent, nullptr, Owner);
}

void UUWSurvivalStatsComponent::OnRep_HungerCurrent()
{
	// Sync the struct with the replicated value
	const float OldHunger = PrevHunger;
	Hunger.Current = ReplicatedHunger;

	if (!FMath::IsNearlyEqual(OldHunger, Hunger.Current, 0.01f))
	{
		OnHungerChanged.Broadcast(Hunger.Current, OldHunger);
	}
	PrevHunger = Hunger.Current;
}

void UUWSurvivalStatsComponent::OnRep_ThirstCurrent()
{
	const float OldThirst = PrevThirst;
	Thirst.Current = ReplicatedThirst;

	if (!FMath::IsNearlyEqual(OldThirst, Thirst.Current, 0.01f))
	{
		OnThirstChanged.Broadcast(Thirst.Current, OldThirst);
	}
	PrevThirst = Thirst.Current;
}

void UUWSurvivalStatsComponent::OnRep_CurrentTemperature()
{
	const float OldTemp = PrevTemperature;

	if (!FMath::IsNearlyEqual(OldTemp, CurrentTemperature, 0.1f))
	{
		OnTemperatureChanged.Broadcast(CurrentTemperature, OldTemp);
	}
	PrevTemperature = CurrentTemperature;
}

void UUWSurvivalStatsComponent::OnRep_OxygenCurrent()
{
	const float OldOxygen = PrevOxygen;

	if (!FMath::IsNearlyEqual(OldOxygen, CurrentOxygen, 0.01f))
	{
		OnOxygenChanged.Broadcast(CurrentOxygen, OldOxygen);

		// Update drowning state on client
		const bool bWasDrowning = bIsDrowning;
		bIsDrowning = (CurrentOxygen <= 0.0f);

		if (bIsDrowning && !bWasDrowning)
		{
			OnDrowningStarted.Broadcast();
		}
		else if (!bIsDrowning && bWasDrowning)
		{
			OnDrowningEnded.Broadcast();
		}
	}
	PrevOxygen = CurrentOxygen;
}
