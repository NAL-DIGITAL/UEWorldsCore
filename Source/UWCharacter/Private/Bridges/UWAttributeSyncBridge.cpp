// Copyright NALWorlds Team. All Rights Reserved.

#include "Bridges/UWAttributeSyncBridge.h"
#include "Character/UWCharacter.h"
#include "GAS/UWAttributeSet.h"
#include "AbilitySystemComponent.h"

UUWAttributeSyncBridge::UUWAttributeSyncBridge()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UUWAttributeSyncBridge::BeginPlay()
{
	Super::BeginPlay();
	CachedOwner = Cast<AUWCharacter>(GetOwner());
	BindAttributeDelegates();
}

void UUWAttributeSyncBridge::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UnbindAttributeDelegates();
	Super::EndPlay(EndPlayReason);
}

void UUWAttributeSyncBridge::BindAttributeDelegates()
{
	AUWCharacter* Owner = CachedOwner.Get();
	if (!Owner) return;

	UAbilitySystemComponent* ASC = Owner->GetAbilitySystemComponent();
	if (!ASC) return;

	HealthHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UUWAttributeSet::GetHealthAttribute()).AddUObject(this, &ThisClass::OnHealthChanged);
	MaxHealthHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UUWAttributeSet::GetMaxHealthAttribute()).AddUObject(this, &ThisClass::OnMaxHealthChanged);
	StaminaHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UUWAttributeSet::GetStaminaAttribute()).AddUObject(this, &ThisClass::OnStaminaChanged);
	MaxStaminaHandle = ASC->GetGameplayAttributeValueChangeDelegate(
		UUWAttributeSet::GetMaxStaminaAttribute()).AddUObject(this, &ThisClass::OnMaxStaminaChanged);
}

void UUWAttributeSyncBridge::UnbindAttributeDelegates()
{
	AUWCharacter* Owner = CachedOwner.Get();
	if (!Owner) return;

	UAbilitySystemComponent* ASC = Owner->GetAbilitySystemComponent();
	if (!ASC) return;

	ASC->GetGameplayAttributeValueChangeDelegate(UUWAttributeSet::GetHealthAttribute()).Remove(HealthHandle);
	ASC->GetGameplayAttributeValueChangeDelegate(UUWAttributeSet::GetMaxHealthAttribute()).Remove(MaxHealthHandle);
	ASC->GetGameplayAttributeValueChangeDelegate(UUWAttributeSet::GetStaminaAttribute()).Remove(StaminaHandle);
	ASC->GetGameplayAttributeValueChangeDelegate(UUWAttributeSet::GetMaxStaminaAttribute()).Remove(MaxStaminaHandle);
}

void UUWAttributeSyncBridge::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	SyncAttributeToMetric(FName("Health"), Data.NewValue, false);
}

void UUWAttributeSyncBridge::OnMaxHealthChanged(const FOnAttributeChangeData& Data)
{
	SyncAttributeToMetric(FName("Health"), Data.NewValue, true);
}

void UUWAttributeSyncBridge::OnStaminaChanged(const FOnAttributeChangeData& Data)
{
	SyncAttributeToMetric(FName("Stamina"), Data.NewValue, false);
}

void UUWAttributeSyncBridge::OnMaxStaminaChanged(const FOnAttributeChangeData& Data)
{
	SyncAttributeToMetric(FName("Stamina"), Data.NewValue, true);
}

void UUWAttributeSyncBridge::SyncAttributeToMetric(FName MetricName, float NewValue, bool bIsMaxAttribute)
{
	AUWCharacter* Owner = CachedOwner.Get();
	if (!Owner) return;

	if (bIsMaxAttribute)
	{
		// Update MaxValue on the metric struct directly
		FUWCharacterMetric* Metric = Owner->FindMetricMutable(MetricName);
		if (Metric)
		{
			Metric->MaxValue = NewValue;
		}
	}
	else
	{
		// Use ForceSetMetric -- bypasses GAS-managed guard, fires OnMetricChanged
		Owner->ForceSetMetric(MetricName, NewValue);
	}
}
