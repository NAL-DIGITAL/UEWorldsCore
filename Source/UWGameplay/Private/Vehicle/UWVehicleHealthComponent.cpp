// Copyright NALWorlds Team. All Rights Reserved.

#include "Vehicle/UWVehicleHealthComponent.h"

UUWVehicleHealthComponent::UUWVehicleHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWVehicleHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	if (Parts.Num() == 0)
	{
		InitializeDefaultParts();
	}

	// Initialize current health to max
	for (FUWVehiclePart& Part : Parts)
	{
		Part.CurrentHealth = Part.MaxHealth;
	}
}

void UUWVehicleHealthComponent::InitializeDefaultParts()
{
	auto AddPart = [this](const FString& TagStr, const FText& Name, float MaxHP, float DamageMult)
	{
		FUWVehiclePart Part;
		Part.PartTag = FGameplayTag::RequestGameplayTag(FName(*TagStr), false);
		Part.DisplayName = Name;
		Part.MaxHealth = MaxHP;
		Part.CurrentHealth = MaxHP;
		Part.DamageMultiplier = DamageMult;
		Parts.Add(Part);
	};

	AddPart(TEXT("UW.Vehicle.Part.Engine"), NSLOCTEXT("Vehicle", "Engine", "Engine"), 150.0f, 1.5f);
	AddPart(TEXT("UW.Vehicle.Part.Transmission"), NSLOCTEXT("Vehicle", "Transmission", "Transmission"), 100.0f, 1.0f);
	AddPart(TEXT("UW.Vehicle.Part.FuelTank"), NSLOCTEXT("Vehicle", "FuelTank", "Fuel Tank"), 80.0f, 2.0f);
	AddPart(TEXT("UW.Vehicle.Part.Wheels"), NSLOCTEXT("Vehicle", "Wheels", "Wheels"), 60.0f, 1.2f);
	AddPart(TEXT("UW.Vehicle.Part.Armor"), NSLOCTEXT("Vehicle", "Armor", "Armor"), 200.0f, 0.5f);
	AddPart(TEXT("UW.Vehicle.Part.Cockpit"), NSLOCTEXT("Vehicle", "Cockpit", "Cockpit"), 120.0f, 1.0f);
}

float UUWVehicleHealthComponent::DamagePart(FGameplayTag PartTag, float Damage, AActor* DamageInstigator)
{
	int32 Index = FindPartIndex(PartTag);
	if (Index < 0 || Damage <= 0.0f)
	{
		return 0.0f;
	}

	FUWVehiclePart& Part = Parts[Index];
	if (!Part.IsFunctional())
	{
		return 0.0f;
	}

	// Apply armor reduction
	float EffectiveDamage = FMath::Max(0.0f, Damage * Part.DamageMultiplier - ArmorRating);
	float ActualDamage = FMath::Min(Part.CurrentHealth, EffectiveDamage);
	Part.CurrentHealth -= ActualDamage;

	OnPartDamaged.Broadcast(PartTag, Part.CurrentHealth, Part.MaxHealth);

	if (!Part.IsFunctional())
	{
		OnPartDestroyed.Broadcast(PartTag);

		if (IsFullyDestroyed())
		{
			OnTotalDestruction.Broadcast();
		}
	}

	return ActualDamage;
}

float UUWVehicleHealthComponent::DamageAtLocation(FVector HitLocation, float Damage, AActor* DamageInstigator)
{
	// If no parts, nothing to damage
	if (Parts.Num() == 0)
	{
		return 0.0f;
	}

	// Find the nearest functional part (simple random distribution for now)
	TArray<int32> FunctionalParts;
	for (int32 i = 0; i < Parts.Num(); i++)
	{
		if (Parts[i].IsFunctional())
		{
			FunctionalParts.Add(i);
		}
	}

	if (FunctionalParts.Num() == 0)
	{
		return 0.0f;
	}

	// Pick a random functional part (weighted by damage multiplier)
	int32 TargetIndex = FunctionalParts[FMath::RandRange(0, FunctionalParts.Num() - 1)];
	return DamagePart(Parts[TargetIndex].PartTag, Damage, DamageInstigator);
}

void UUWVehicleHealthComponent::DamageAll(float TotalDamage, AActor* DamageInstigator)
{
	if (Parts.Num() == 0 || TotalDamage <= 0.0f)
	{
		return;
	}

	float DamagePerPart = TotalDamage / Parts.Num();
	for (const FUWVehiclePart& Part : Parts)
	{
		if (Part.IsFunctional())
		{
			DamagePart(Part.PartTag, DamagePerPart, DamageInstigator);
		}
	}
}

float UUWVehicleHealthComponent::RepairPart(FGameplayTag PartTag, float HealAmount)
{
	int32 Index = FindPartIndex(PartTag);
	if (Index < 0 || HealAmount <= 0.0f)
	{
		return 0.0f;
	}

	FUWVehiclePart& Part = Parts[Index];
	float ActualHeal = FMath::Min(Part.MaxHealth - Part.CurrentHealth, HealAmount);
	Part.CurrentHealth += ActualHeal;

	return ActualHeal;
}

void UUWVehicleHealthComponent::RepairAll()
{
	for (FUWVehiclePart& Part : Parts)
	{
		Part.CurrentHealth = Part.MaxHealth;
	}
}

bool UUWVehicleHealthComponent::GetPart(FGameplayTag PartTag, FUWVehiclePart& OutPart) const
{
	int32 Index = FindPartIndex(PartTag);
	if (Index >= 0)
	{
		OutPart = Parts[Index];
		return true;
	}
	return false;
}

bool UUWVehicleHealthComponent::IsPartFunctional(FGameplayTag PartTag) const
{
	int32 Index = FindPartIndex(PartTag);
	return Index >= 0 && Parts[Index].IsFunctional();
}

float UUWVehicleHealthComponent::GetOverallHealthPercent() const
{
	if (Parts.Num() == 0)
	{
		return 1.0f;
	}

	float TotalPercent = 0.0f;
	for (const FUWVehiclePart& Part : Parts)
	{
		TotalPercent += Part.GetHealthPercent();
	}
	return TotalPercent / Parts.Num();
}

bool UUWVehicleHealthComponent::IsFullyDestroyed() const
{
	for (const FUWVehiclePart& Part : Parts)
	{
		if (Part.IsFunctional())
		{
			return false;
		}
	}
	return Parts.Num() > 0;
}

int32 UUWVehicleHealthComponent::GetDestroyedPartCount() const
{
	int32 Count = 0;
	for (const FUWVehiclePart& Part : Parts)
	{
		if (!Part.IsFunctional())
		{
			Count++;
		}
	}
	return Count;
}

int32 UUWVehicleHealthComponent::FindPartIndex(FGameplayTag PartTag) const
{
	for (int32 i = 0; i < Parts.Num(); i++)
	{
		if (Parts[i].PartTag == PartTag)
		{
			return i;
		}
	}
	return -1;
}
