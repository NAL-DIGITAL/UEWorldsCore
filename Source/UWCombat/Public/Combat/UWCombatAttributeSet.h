// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "UWCombatAttributeSet.generated.h"

#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

/**
 * Combat-specific attributes for the tiered damage pipeline.
 * Inspired by EternalCrusadeResurrection's ECRCombatSet.
 *
 * Damage flow: IncomingDamage -> Shield absorption -> Armor mitigation -> Health reduction -> Bleeding
 */
UCLASS()
class UWCOMBAT_API UUWCombatAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UUWCombatAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	// --- Offensive ---

	/** Base damage output multiplier */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_BaseDamage, Category = "UW|Combat")
	FGameplayAttributeData BaseDamage;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, BaseDamage)

	/** Outgoing melee damage multiplier */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_MeleeDamageMultiplier, Category = "UW|Combat")
	FGameplayAttributeData MeleeDamageMultiplier;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, MeleeDamageMultiplier)

	/** Outgoing ranged damage multiplier */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_RangedDamageMultiplier, Category = "UW|Combat")
	FGameplayAttributeData RangedDamageMultiplier;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, RangedDamageMultiplier)

	// --- Defensive ---

	/** Armor value — reduces incoming damage after shield absorption */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Armor, Category = "UW|Combat")
	FGameplayAttributeData Armor;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, Armor)

	/** Armor penetration — reduces target's effective armor */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ArmorPenetration, Category = "UW|Combat")
	FGameplayAttributeData ArmorPenetration;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, ArmorPenetration)

	/** Toughness — flat damage reduction */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Toughness, Category = "UW|Combat")
	FGameplayAttributeData Toughness;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, Toughness)

	/** Incoming damage multiplier (0.5 = takes half damage) */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_IncomingDamageMultiplier, Category = "UW|Combat")
	FGameplayAttributeData IncomingDamageMultiplier;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, IncomingDamageMultiplier)

	// --- Critical ---

	/** Critical hit chance (0-1) */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_CritChance, Category = "UW|Combat")
	FGameplayAttributeData CritChance;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, CritChance)

	/** Critical hit damage multiplier (default 2.0) */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_CritDamage, Category = "UW|Combat")
	FGameplayAttributeData CritDamage;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, CritDamage)

	/** Block chance (0-1) — chance to take reduced damage */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_BlockChance, Category = "UW|Combat")
	FGameplayAttributeData BlockChance;
	ATTRIBUTE_ACCESSORS(UUWCombatAttributeSet, BlockChance)

protected:
	UFUNCTION() void OnRep_BaseDamage(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_MeleeDamageMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_RangedDamageMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Armor(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_ArmorPenetration(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Toughness(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_IncomingDamageMultiplier(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_CritChance(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_CritDamage(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_BlockChance(const FGameplayAttributeData& OldValue);
};
