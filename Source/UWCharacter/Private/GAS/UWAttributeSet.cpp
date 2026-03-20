// Copyright NALWorlds Team. All Rights Reserved.

#include "GAS/UWAttributeSet.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"
#include "Character/UWCharacter.h"

UUWAttributeSet::UUWAttributeSet()
{
	InitHealth(100.0f);
	InitMaxHealth(100.0f);
	InitStamina(100.0f);
	InitMaxStamina(100.0f);
}

void UUWAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UUWAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWAttributeSet, Stamina, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWAttributeSet, MaxStamina, COND_None, REPNOTIFY_Always);
}

void UUWAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetStaminaAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxStamina());
	}
}

void UUWAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	AUWCharacter* OwnerChar = Cast<AUWCharacter>(GetOwningActor());
	if (!OwnerChar)
	{
		return;
	}

	if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
	{
		const float Damage = GetIncomingDamage();
		SetIncomingDamage(0.0f);
		if (Damage > 0.0f)
		{
			const float NewHealth = FMath::Clamp(GetHealth() - Damage, 0.0f, GetMaxHealth());
			SetHealth(NewHealth);
			// Sync GAS → metric struct (no feedback loop — UpdateMetricFromGAS doesn't call SyncMetricToGAS)
			OwnerChar->UpdateMetricFromGAS(GetHealthAttribute(), NewHealth);
		}
	}
	else if (Data.EvaluatedData.Attribute == GetIncomingHealingAttribute())
	{
		const float Healing = GetIncomingHealing();
		SetIncomingHealing(0.0f);
		if (Healing > 0.0f)
		{
			const float NewHealth = FMath::Clamp(GetHealth() + Healing, 0.0f, GetMaxHealth());
			SetHealth(NewHealth);
			OwnerChar->UpdateMetricFromGAS(GetHealthAttribute(), NewHealth);
		}
	}
	else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
		OwnerChar->UpdateMetricFromGAS(GetHealthAttribute(), GetHealth());
	}
}

void UUWAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UUWAttributeSet, Health, OldValue);

	// Sync GAS → metric struct on client (Health struct is not replicated, GAS is canonical)
	if (AUWCharacter* OwnerChar = Cast<AUWCharacter>(GetOwningActor()))
	{
		OwnerChar->UpdateMetricFromGAS(GetHealthAttribute(), GetHealth());
	}
}

void UUWAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UUWAttributeSet, MaxHealth, OldValue);

	if (AUWCharacter* OwnerChar = Cast<AUWCharacter>(GetOwningActor()))
	{
		OwnerChar->UpdateMetricFromGAS(GetMaxHealthAttribute(), GetMaxHealth());
	}
}

void UUWAttributeSet::OnRep_Stamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UUWAttributeSet, Stamina, OldValue);

	if (AUWCharacter* OwnerChar = Cast<AUWCharacter>(GetOwningActor()))
	{
		OwnerChar->UpdateMetricFromGAS(GetStaminaAttribute(), GetStamina());
	}
}

void UUWAttributeSet::OnRep_MaxStamina(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UUWAttributeSet, MaxStamina, OldValue);

	if (AUWCharacter* OwnerChar = Cast<AUWCharacter>(GetOwningActor()))
	{
		OwnerChar->UpdateMetricFromGAS(GetMaxStaminaAttribute(), GetMaxStamina());
	}
}
