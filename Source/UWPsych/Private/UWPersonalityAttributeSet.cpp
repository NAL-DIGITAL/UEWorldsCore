// Copyright NALWorlds Team. All Rights Reserved.

#include "UWPersonalityAttributeSet.h"
#include "Net/UnrealNetwork.h"

UUWPersonalityAttributeSet::UUWPersonalityAttributeSet()
{
	// 50 = neutral midpoint of the 0-100 scale.
	InitOpenness(50.0f);
	InitConscientiousness(50.0f);
	InitExtraversion(50.0f);
	InitAgreeableness(50.0f);
	InitNeuroticism(50.0f);
}

void UUWPersonalityAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UUWPersonalityAttributeSet, Openness,          COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWPersonalityAttributeSet, Conscientiousness, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWPersonalityAttributeSet, Extraversion,      COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWPersonalityAttributeSet, Agreeableness,     COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWPersonalityAttributeSet, Neuroticism,       COND_None, REPNOTIFY_Always);
}

void UUWPersonalityAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// All Big Five traits live on the canonical 0-100 scale.
	if (Attribute == GetOpennessAttribute() ||
		Attribute == GetConscientiousnessAttribute() ||
		Attribute == GetExtraversionAttribute() ||
		Attribute == GetAgreeablenessAttribute() ||
		Attribute == GetNeuroticismAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 100.0f);
	}
}

void UUWPersonalityAttributeSet::OnRep_Openness(const FGameplayAttributeData& OldValue)          { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWPersonalityAttributeSet, Openness, OldValue); }
void UUWPersonalityAttributeSet::OnRep_Conscientiousness(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWPersonalityAttributeSet, Conscientiousness, OldValue); }
void UUWPersonalityAttributeSet::OnRep_Extraversion(const FGameplayAttributeData& OldValue)      { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWPersonalityAttributeSet, Extraversion, OldValue); }
void UUWPersonalityAttributeSet::OnRep_Agreeableness(const FGameplayAttributeData& OldValue)     { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWPersonalityAttributeSet, Agreeableness, OldValue); }
void UUWPersonalityAttributeSet::OnRep_Neuroticism(const FGameplayAttributeData& OldValue)       { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWPersonalityAttributeSet, Neuroticism, OldValue); }
