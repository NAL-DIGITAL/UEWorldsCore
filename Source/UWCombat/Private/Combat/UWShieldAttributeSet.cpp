// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWShieldAttributeSet.h"
#include "Net/UnrealNetwork.h"
#include "GameplayEffectExtension.h"
#include "GameplayEffect.h"
#include "AbilitySystemComponent.h"
#include "GAS/UWAttributeSet.h"
#include "ScalableFloat.h"

UUWShieldAttributeSet::UUWShieldAttributeSet()
{
	InitShield(0.0f);
	InitMaxShield(100.0f);
	InitShieldRegenRate(10.0f);
	InitShieldRegenDelay(3.0f);
	InitBleedingDamage(0.0f);
	InitMaxBleedingDamage(100.0f);
	InitIncomingShieldDamage(0.0f);
}

void UUWShieldAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UUWShieldAttributeSet, Shield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWShieldAttributeSet, MaxShield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWShieldAttributeSet, ShieldRegenRate, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWShieldAttributeSet, ShieldRegenDelay, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWShieldAttributeSet, BleedingDamage, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWShieldAttributeSet, MaxBleedingDamage, COND_None, REPNOTIFY_Always);
}

void UUWShieldAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetShieldAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxShield());
	}
	else if (Attribute == GetMaxShieldAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetBleedingDamageAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxBleedingDamage());
	}
}

void UUWShieldAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetIncomingShieldDamageAttribute())
	{
		float DamageAmount = GetIncomingShieldDamage();
		SetIncomingShieldDamage(0.0f);

		if (DamageAmount <= 0.0f)
		{
			return;
		}

		// Track if shield was active
		bShieldWasActive = GetShield() > 0.0f;

		// Shield absorbs first
		float CurrentShield = GetShield();
		if (CurrentShield > 0.0f)
		{
			float AbsorbedByShield = FMath::Min(CurrentShield, DamageAmount);
			float NewShield = CurrentShield - AbsorbedByShield;
			SetShield(NewShield);
			DamageAmount -= AbsorbedByShield;

			AActor* TargetActor = Data.Target.GetOwnerActor();
			AActor* InstigatorActor = Data.EffectSpec.GetEffectContext().GetOriginalInstigator();
			OnShieldChanged.Broadcast(InstigatorActor, TargetActor, CurrentShield, NewShield);

			// Shield broke
			if (NewShield <= 0.0f && bShieldWasActive)
			{
				OnShieldBroken.Broadcast(TargetActor);
			}
		}

		// Forward overflow damage to health via UUWAttributeSet::IncomingDamage.
		// We reuse a single pre-created UGameplayEffect template to avoid allocating
		// a new UObject per hit, which caused GC pressure in sustained combat.
		if (DamageAmount > 0.0f)
		{
			UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
			if (ASC && ASC->GetSet<UUWAttributeSet>())
			{
				UGameplayEffect* Effect = GetOrCreateOverflowEffect();
				if (Effect && Effect->Modifiers.Num() > 0)
				{
					// Update the magnitude on the existing modifier to match current overflow
					FScalableFloat MagnitudeValue;
					MagnitudeValue.Value = DamageAmount;
					Effect->Modifiers[0].ModifierMagnitude = FGameplayEffectModifierMagnitude(MagnitudeValue);

					// Carry forward the original effect context so that instigator/causer
					// information is preserved for kill attribution and hit reactions
					FGameplayEffectContextHandle ContextHandle = Data.EffectSpec.GetEffectContext();
					if (!ContextHandle.IsValid())
					{
						ContextHandle = ASC->MakeEffectContext();
					}
					FGameplayEffectSpec OverflowSpec(Effect, ContextHandle, 1.0f);
					ASC->ApplyGameplayEffectSpecToSelf(OverflowSpec);
				}
			}
		}
	}
}

UGameplayEffect* UUWShieldAttributeSet::GetOrCreateOverflowEffect()
{
	if (!OverflowDamageEffect)
	{
		OverflowDamageEffect = NewObject<UGameplayEffect>(this, TEXT("ShieldOverflowDamage"));
		OverflowDamageEffect->DurationPolicy = EGameplayEffectDurationType::Instant;

		FGameplayModifierInfo Modifier;
		Modifier.Attribute = UUWAttributeSet::GetIncomingDamageAttribute();
		Modifier.ModifierOp = EGameplayModOp::Additive;

		FScalableFloat MagnitudeValue;
		MagnitudeValue.Value = 0.0f; // Will be updated before each use
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(MagnitudeValue);

		OverflowDamageEffect->Modifiers.Add(Modifier);
	}
	return OverflowDamageEffect;
}

void UUWShieldAttributeSet::OnRep_Shield(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWShieldAttributeSet, Shield, OldValue); }
void UUWShieldAttributeSet::OnRep_MaxShield(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWShieldAttributeSet, MaxShield, OldValue); }
void UUWShieldAttributeSet::OnRep_ShieldRegenRate(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWShieldAttributeSet, ShieldRegenRate, OldValue); }
void UUWShieldAttributeSet::OnRep_ShieldRegenDelay(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWShieldAttributeSet, ShieldRegenDelay, OldValue); }
void UUWShieldAttributeSet::OnRep_BleedingDamage(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWShieldAttributeSet, BleedingDamage, OldValue); }
void UUWShieldAttributeSet::OnRep_MaxBleedingDamage(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWShieldAttributeSet, MaxBleedingDamage, OldValue); }
