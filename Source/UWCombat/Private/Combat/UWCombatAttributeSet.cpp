// Copyright NALWorlds Team. All Rights Reserved.

#include "Combat/UWCombatAttributeSet.h"
#include "Net/UnrealNetwork.h"

UUWCombatAttributeSet::UUWCombatAttributeSet()
{
	InitBaseDamage(10.0f);
	InitMeleeDamageMultiplier(1.0f);
	InitRangedDamageMultiplier(1.0f);
	InitArmor(0.0f);
	InitArmorPenetration(0.0f);
	InitToughness(0.0f);
	InitIncomingDamageMultiplier(1.0f);
	InitCritChance(0.05f);
	InitCritDamage(2.0f);
	InitBlockChance(0.0f);
}

void UUWCombatAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, BaseDamage, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, MeleeDamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, RangedDamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, Armor, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, ArmorPenetration, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, Toughness, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, IncomingDamageMultiplier, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, CritChance, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, CritDamage, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWCombatAttributeSet, BlockChance, COND_None, REPNOTIFY_Always);
}

void UUWCombatAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// Clamp percentages
	if (Attribute == GetCritChanceAttribute() || Attribute == GetBlockChanceAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 1.0f);
	}
	// Ensure multipliers don't go negative
	if (Attribute == GetMeleeDamageMultiplierAttribute() ||
		Attribute == GetRangedDamageMultiplierAttribute() ||
		Attribute == GetIncomingDamageMultiplierAttribute() ||
		Attribute == GetCritDamageAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
}

void UUWCombatAttributeSet::OnRep_BaseDamage(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, BaseDamage, OldValue); }
void UUWCombatAttributeSet::OnRep_MeleeDamageMultiplier(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, MeleeDamageMultiplier, OldValue); }
void UUWCombatAttributeSet::OnRep_RangedDamageMultiplier(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, RangedDamageMultiplier, OldValue); }
void UUWCombatAttributeSet::OnRep_Armor(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, Armor, OldValue); }
void UUWCombatAttributeSet::OnRep_ArmorPenetration(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, ArmorPenetration, OldValue); }
void UUWCombatAttributeSet::OnRep_Toughness(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, Toughness, OldValue); }
void UUWCombatAttributeSet::OnRep_IncomingDamageMultiplier(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, IncomingDamageMultiplier, OldValue); }
void UUWCombatAttributeSet::OnRep_CritChance(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, CritChance, OldValue); }
void UUWCombatAttributeSet::OnRep_CritDamage(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, CritDamage, OldValue); }
void UUWCombatAttributeSet::OnRep_BlockChance(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWCombatAttributeSet, BlockChance, OldValue); }
