// Copyright NALWorlds Team. All Rights Reserved.

#include "UWNeedsAttributeSet.h"
#include "Net/UnrealNetwork.h"

UUWNeedsAttributeSet::UUWNeedsAttributeSet()
{
	// Biological
	InitHunger(0.0f);
	InitThirst(0.0f);
	InitFatigue(0.0f);
	InitPain(0.0f);
	InitBodyTemperatureC(37.0f);
	InitBloodLevel(100.0f);
	InitSleepDeprivation(0.0f);
	InitWetness(0.0f);
	InitEndurance(0.0f);
	InitOxygenLevel(0.0f);

	// Psychological
	InitMood(0.0f);
	InitStress(0.0f);
	InitBoredom(0.0f);
	InitUnhappiness(0.0f);
	InitPanic(0.0f);

	// Social
	InitSocialNeed(0.0f);
	InitLoneliness(0.0f);

	// Substance
	InitBloodAlcohol(0.0f);
	InitStimulantLevel(0.0f);
}

void UUWNeedsAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	// Biological
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Hunger,            COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Thirst,            COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Fatigue,           COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Pain,              COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, BodyTemperatureC,  COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, BloodLevel,        COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, SleepDeprivation,  COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Wetness,           COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Endurance,         COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, OxygenLevel,       COND_None, REPNOTIFY_Always);

	// Psychological
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Mood,              COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Stress,            COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Boredom,           COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Unhappiness,       COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Panic,             COND_None, REPNOTIFY_Always);

	// Social
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, SocialNeed,        COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, Loneliness,        COND_None, REPNOTIFY_Always);

	// Substance
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, BloodAlcohol,      COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWNeedsAttributeSet, StimulantLevel,    COND_None, REPNOTIFY_Always);
}

void UUWNeedsAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// Biological — most are 0..100
	if (Attribute == GetHungerAttribute() ||
		Attribute == GetThirstAttribute() ||
		Attribute == GetFatigueAttribute() ||
		Attribute == GetPainAttribute() ||
		Attribute == GetBloodLevelAttribute() ||
		Attribute == GetSleepDeprivationAttribute() ||
		Attribute == GetWetnessAttribute() ||
		Attribute == GetEnduranceAttribute() ||
		Attribute == GetOxygenLevelAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 100.0f);
	}
	// Body temperature — physiological survivable range (clinical extremes).
	else if (Attribute == GetBodyTemperatureCAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 20.0f, 50.0f);
	}
	// Mood — signed
	else if (Attribute == GetMoodAttribute())
	{
		NewValue = FMath::Clamp(NewValue, -100.0f, 100.0f);
	}
	// Psychological unsigned
	else if (Attribute == GetStressAttribute() ||
		Attribute == GetBoredomAttribute() ||
		Attribute == GetUnhappinessAttribute() ||
		Attribute == GetPanicAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 100.0f);
	}
	// Social
	else if (Attribute == GetSocialNeedAttribute() ||
		Attribute == GetLonelinessAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 100.0f);
	}
	// Substance
	else if (Attribute == GetBloodAlcoholAttribute() ||
		Attribute == GetStimulantLevelAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 100.0f);
	}
}

void UUWNeedsAttributeSet::OnRep_Hunger(const FGameplayAttributeData& OldValue)            { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Hunger,           OldValue); }
void UUWNeedsAttributeSet::OnRep_Thirst(const FGameplayAttributeData& OldValue)            { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Thirst,           OldValue); }
void UUWNeedsAttributeSet::OnRep_Fatigue(const FGameplayAttributeData& OldValue)           { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Fatigue,          OldValue); }
void UUWNeedsAttributeSet::OnRep_Pain(const FGameplayAttributeData& OldValue)              { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Pain,             OldValue); }
void UUWNeedsAttributeSet::OnRep_BodyTemperatureC(const FGameplayAttributeData& OldValue)  { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, BodyTemperatureC, OldValue); }
void UUWNeedsAttributeSet::OnRep_BloodLevel(const FGameplayAttributeData& OldValue)        { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, BloodLevel,       OldValue); }
void UUWNeedsAttributeSet::OnRep_SleepDeprivation(const FGameplayAttributeData& OldValue)  { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, SleepDeprivation, OldValue); }
void UUWNeedsAttributeSet::OnRep_Wetness(const FGameplayAttributeData& OldValue)           { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Wetness,          OldValue); }
void UUWNeedsAttributeSet::OnRep_Endurance(const FGameplayAttributeData& OldValue)         { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Endurance,        OldValue); }
void UUWNeedsAttributeSet::OnRep_OxygenLevel(const FGameplayAttributeData& OldValue)       { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, OxygenLevel,      OldValue); }

void UUWNeedsAttributeSet::OnRep_Mood(const FGameplayAttributeData& OldValue)              { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Mood,             OldValue); }
void UUWNeedsAttributeSet::OnRep_Stress(const FGameplayAttributeData& OldValue)            { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Stress,           OldValue); }
void UUWNeedsAttributeSet::OnRep_Boredom(const FGameplayAttributeData& OldValue)           { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Boredom,          OldValue); }
void UUWNeedsAttributeSet::OnRep_Unhappiness(const FGameplayAttributeData& OldValue)       { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Unhappiness,      OldValue); }
void UUWNeedsAttributeSet::OnRep_Panic(const FGameplayAttributeData& OldValue)             { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Panic,            OldValue); }

void UUWNeedsAttributeSet::OnRep_SocialNeed(const FGameplayAttributeData& OldValue)        { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, SocialNeed,       OldValue); }
void UUWNeedsAttributeSet::OnRep_Loneliness(const FGameplayAttributeData& OldValue)        { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, Loneliness,       OldValue); }

void UUWNeedsAttributeSet::OnRep_BloodAlcohol(const FGameplayAttributeData& OldValue)      { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, BloodAlcohol,     OldValue); }
void UUWNeedsAttributeSet::OnRep_StimulantLevel(const FGameplayAttributeData& OldValue)    { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWNeedsAttributeSet, StimulantLevel,   OldValue); }
