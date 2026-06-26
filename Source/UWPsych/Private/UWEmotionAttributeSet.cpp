// Copyright NALWorlds Team. All Rights Reserved.

#include "UWEmotionAttributeSet.h"
#include "Net/UnrealNetwork.h"

UUWEmotionAttributeSet::UUWEmotionAttributeSet()
{
	// Emotional state starts neutral; appraisal pushes specific emotions upward,
	// decay (handled in the component tick) pulls them back toward 0.
	InitJoy(0.0f);
	InitSadness(0.0f);
	InitAnger(0.0f);
	InitFear(0.0f);
	InitTrust(0.0f);
	InitDisgust(0.0f);
	InitSurprise(0.0f);
	InitAnticipation(0.0f);
}

void UUWEmotionAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UUWEmotionAttributeSet, Joy,          COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWEmotionAttributeSet, Sadness,      COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWEmotionAttributeSet, Anger,        COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWEmotionAttributeSet, Fear,         COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWEmotionAttributeSet, Trust,        COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWEmotionAttributeSet, Disgust,      COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWEmotionAttributeSet, Surprise,     COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UUWEmotionAttributeSet, Anticipation, COND_None, REPNOTIFY_Always);
}

void UUWEmotionAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	// All eight emotion intensities live on the canonical 0-100 scale.
	if (Attribute == GetJoyAttribute()       ||
		Attribute == GetSadnessAttribute()   ||
		Attribute == GetAngerAttribute()     ||
		Attribute == GetFearAttribute()      ||
		Attribute == GetTrustAttribute()     ||
		Attribute == GetDisgustAttribute()   ||
		Attribute == GetSurpriseAttribute()  ||
		Attribute == GetAnticipationAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, 100.0f);
	}
}

void UUWEmotionAttributeSet::OnRep_Joy(const FGameplayAttributeData& OldValue)          { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWEmotionAttributeSet, Joy, OldValue); }
void UUWEmotionAttributeSet::OnRep_Sadness(const FGameplayAttributeData& OldValue)      { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWEmotionAttributeSet, Sadness, OldValue); }
void UUWEmotionAttributeSet::OnRep_Anger(const FGameplayAttributeData& OldValue)        { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWEmotionAttributeSet, Anger, OldValue); }
void UUWEmotionAttributeSet::OnRep_Fear(const FGameplayAttributeData& OldValue)         { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWEmotionAttributeSet, Fear, OldValue); }
void UUWEmotionAttributeSet::OnRep_Trust(const FGameplayAttributeData& OldValue)        { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWEmotionAttributeSet, Trust, OldValue); }
void UUWEmotionAttributeSet::OnRep_Disgust(const FGameplayAttributeData& OldValue)      { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWEmotionAttributeSet, Disgust, OldValue); }
void UUWEmotionAttributeSet::OnRep_Surprise(const FGameplayAttributeData& OldValue)     { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWEmotionAttributeSet, Surprise, OldValue); }
void UUWEmotionAttributeSet::OnRep_Anticipation(const FGameplayAttributeData& OldValue) { GAMEPLAYATTRIBUTE_REPNOTIFY(UUWEmotionAttributeSet, Anticipation, OldValue); }
