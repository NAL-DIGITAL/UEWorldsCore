// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "UWShieldAttributeSet.generated.h"

#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnShieldChanged, AActor*, InstigatorActor, AActor*, TargetActor, float, OldValue, float, NewValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnShieldBroken, AActor*, TargetActor);

/**
 * Shield attribute set — first layer of tiered damage absorption.
 * Inspired by EternalCrusadeResurrection's ECRCharacterHealthSet and ECRShieldSet.
 *
 * Damage pipeline: IncomingDamage → Shield absorbs first → overflow goes to Health → excess creates Bleeding
 */
UCLASS()
class UWCOMBAT_API UUWShieldAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UUWShieldAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

	// --- Shield ---

	/** Current shield value — absorbs damage before health */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Shield, Category = "UW|Shield")
	FGameplayAttributeData Shield;
	ATTRIBUTE_ACCESSORS(UUWShieldAttributeSet, Shield)

	/** Maximum shield capacity */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxShield, Category = "UW|Shield")
	FGameplayAttributeData MaxShield;
	ATTRIBUTE_ACCESSORS(UUWShieldAttributeSet, MaxShield)

	/** Shield regeneration rate per second */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ShieldRegenRate, Category = "UW|Shield")
	FGameplayAttributeData ShieldRegenRate;
	ATTRIBUTE_ACCESSORS(UUWShieldAttributeSet, ShieldRegenRate)

	/** Delay in seconds after taking damage before shield starts regenerating */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ShieldRegenDelay, Category = "UW|Shield")
	FGameplayAttributeData ShieldRegenDelay;
	ATTRIBUTE_ACCESSORS(UUWShieldAttributeSet, ShieldRegenDelay)

	// --- Bleeding (damage-over-time from overflow) ---

	/** Current bleeding health — when health reaches zero, excess damage creates bleeding.
	 *  Bleeding reduces health over time if not treated. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_BleedingDamage, Category = "UW|Shield")
	FGameplayAttributeData BleedingDamage;
	ATTRIBUTE_ACCESSORS(UUWShieldAttributeSet, BleedingDamage)

	/** Maximum bleeding before instant death */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MaxBleedingDamage, Category = "UW|Shield")
	FGameplayAttributeData MaxBleedingDamage;
	ATTRIBUTE_ACCESSORS(UUWShieldAttributeSet, MaxBleedingDamage)

	// --- Meta (server-only, not replicated) ---

	/** Incoming shield damage — set by execution calculations, consumed in PostGameplayEffectExecute */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Shield|Meta")
	FGameplayAttributeData IncomingShieldDamage;
	ATTRIBUTE_ACCESSORS(UUWShieldAttributeSet, IncomingShieldDamage)

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "UW|Shield")
	FOnShieldChanged OnShieldChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Shield")
	FOnShieldBroken OnShieldBroken;

protected:
	UFUNCTION() void OnRep_Shield(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxShield(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_ShieldRegenRate(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_ShieldRegenDelay(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_BleedingDamage(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MaxBleedingDamage(const FGameplayAttributeData& OldValue);

	/** Whether shield was above zero before last damage application */
	bool bShieldWasActive = false;

	/** Pre-created template for forwarding overflow damage to health.
	 *  Reused on every shield-break hit instead of creating a new UGameplayEffect per hit. */
	UPROPERTY()
	TObjectPtr<UGameplayEffect> OverflowDamageEffect = nullptr;

	/** Lazily initialize the overflow damage effect template. */
	UGameplayEffect* GetOrCreateOverflowEffect();
};
