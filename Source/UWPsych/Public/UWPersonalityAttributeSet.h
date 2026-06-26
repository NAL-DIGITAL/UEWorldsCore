// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "UWPersonalityAttributeSet.generated.h"

#ifndef ATTRIBUTE_ACCESSORS
#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)
#endif

/**
 * Big Five (OCEAN) personality traits.
 *
 * Each trait is a 0-100 scalar with 50 = neutral.  Values are clamped in
 * PreAttributeChange so external systems (effects, Lua) cannot push beyond
 * the canonical range.
 *
 * Reference: docs/architecture/universal-simulation-architecture.md §6.6
 */
UCLASS()
class UWPSYCH_API UUWPersonalityAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UUWPersonalityAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	/** Openness to experience (0-100, 50 = neutral). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Openness, Category = "UW|Personality")
	FGameplayAttributeData Openness;
	ATTRIBUTE_ACCESSORS(UUWPersonalityAttributeSet, Openness)

	/** Conscientiousness (0-100, 50 = neutral). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Conscientiousness, Category = "UW|Personality")
	FGameplayAttributeData Conscientiousness;
	ATTRIBUTE_ACCESSORS(UUWPersonalityAttributeSet, Conscientiousness)

	/** Extraversion (0-100, 50 = neutral). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Extraversion, Category = "UW|Personality")
	FGameplayAttributeData Extraversion;
	ATTRIBUTE_ACCESSORS(UUWPersonalityAttributeSet, Extraversion)

	/** Agreeableness (0-100, 50 = neutral). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Agreeableness, Category = "UW|Personality")
	FGameplayAttributeData Agreeableness;
	ATTRIBUTE_ACCESSORS(UUWPersonalityAttributeSet, Agreeableness)

	/** Neuroticism (0-100, 50 = neutral). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Neuroticism, Category = "UW|Personality")
	FGameplayAttributeData Neuroticism;
	ATTRIBUTE_ACCESSORS(UUWPersonalityAttributeSet, Neuroticism)

protected:
	UFUNCTION() void OnRep_Openness(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Conscientiousness(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Extraversion(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Agreeableness(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Neuroticism(const FGameplayAttributeData& OldValue);
};
