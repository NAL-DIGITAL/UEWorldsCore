// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "UWEmotionAttributeSet.generated.h"

#ifndef ATTRIBUTE_ACCESSORS
#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)
#endif

/**
 * Plutchik's eight primary emotions, stored as 0-100 attribute scalars.
 *
 * Values start at 0 (no emotional charge) and decay over time
 * (handled by UUWEmotionComponent::TickComponent).  Appraisal events written
 * by GAMYGDALA-style OCC derivation push the per-emotion intensities up.
 *
 * Reference: docs/architecture/universal-simulation-architecture.md §6.6
 */
UCLASS()
class UWPSYCH_API UUWEmotionAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UUWEmotionAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Joy, Category = "UW|Emotion")
	FGameplayAttributeData Joy;
	ATTRIBUTE_ACCESSORS(UUWEmotionAttributeSet, Joy)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Sadness, Category = "UW|Emotion")
	FGameplayAttributeData Sadness;
	ATTRIBUTE_ACCESSORS(UUWEmotionAttributeSet, Sadness)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Anger, Category = "UW|Emotion")
	FGameplayAttributeData Anger;
	ATTRIBUTE_ACCESSORS(UUWEmotionAttributeSet, Anger)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Fear, Category = "UW|Emotion")
	FGameplayAttributeData Fear;
	ATTRIBUTE_ACCESSORS(UUWEmotionAttributeSet, Fear)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Trust, Category = "UW|Emotion")
	FGameplayAttributeData Trust;
	ATTRIBUTE_ACCESSORS(UUWEmotionAttributeSet, Trust)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Disgust, Category = "UW|Emotion")
	FGameplayAttributeData Disgust;
	ATTRIBUTE_ACCESSORS(UUWEmotionAttributeSet, Disgust)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Surprise, Category = "UW|Emotion")
	FGameplayAttributeData Surprise;
	ATTRIBUTE_ACCESSORS(UUWEmotionAttributeSet, Surprise)

	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Anticipation, Category = "UW|Emotion")
	FGameplayAttributeData Anticipation;
	ATTRIBUTE_ACCESSORS(UUWEmotionAttributeSet, Anticipation)

protected:
	UFUNCTION() void OnRep_Joy(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Sadness(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Anger(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Fear(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Trust(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Disgust(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Surprise(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Anticipation(const FGameplayAttributeData& OldValue);
};
