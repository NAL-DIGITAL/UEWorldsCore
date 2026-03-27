// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWShieldAttributeSet.h"
#include "Net/UnrealNetwork.h"
#include "GameplayEffectExtension.h"
#include "GameplayEffect.h"
#include "AbilitySystemComponent.h"
#include "GAS/UWAttributeSet.h"
#include "ScalableFloat.h"
#include "Core/UWGameplayTags.h"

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
		// Only sanity-clamp to non-negative here. Full clamping to MaxShield is done
		// in PostGameplayEffectExecute where both values are committed. Using GetMaxShield()
		// here would read the OLD committed value, not the pending one (classic GAS antipattern).
		NewValue = FMath::Max(NewValue, 0.0f);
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
					FGameplayEffectContextHandle ContextHandle = Data.EffectSpec.GetEffectContext();
					if (!ContextHandle.IsValid())
					{
						ContextHandle = ASC->MakeEffectContext();
					}
					FGameplayEffectSpec OverflowSpec(Effect, ContextHandle, 1.0f);

					// Set magnitude on the spec, not the shared effect template
					OverflowSpec.SetSetByCallerMagnitude(UWTags::Damage_Overflow.GetTag(), DamageAmount);

					ASC->ApplyGameplayEffectSpecToSelf(OverflowSpec);
				}
			}
		}
	}

	// Clamp Shield to [0, MaxShield] after all modifications are committed.
	// This is the correct place (not PreAttributeChange) because both Shield and
	// MaxShield have their final committed values here.
	SetShield(FMath::Clamp(GetShield(), 0.0f, GetMaxShield()));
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

		FSetByCallerFloat SetByCallerMagnitude;
		SetByCallerMagnitude.DataTag = UWTags::Damage_Overflow.GetTag();
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCallerMagnitude);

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
