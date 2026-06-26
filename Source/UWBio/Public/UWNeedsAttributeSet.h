// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWNeedsAttributeSet — biological, psychological, social, substance needs.
// See docs/architecture/universal-simulation-architecture.md section 6.6.
//
// Scales:
//   Biological        : 0..100 (100 = critical)  except BodyTemperatureC (°C)
//                                                  and BloodLevel (100 = normal)
//   Psychological     : 0..100  except Mood (-100..+100)
//   Social/Substance  : 0..100
//
// Consumer adds the set to the ASC via:
//   ASC->AddAttributeSetSubobject(NewObject<UUWNeedsAttributeSet>(Owner));

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "UWNeedsAttributeSet.generated.h"

#define ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

UCLASS()
class UWBIO_API UUWNeedsAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UUWNeedsAttributeSet();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	// =========================================================================
	// Biological (0-100 scale unless noted; 100 = critical for most)
	// =========================================================================

	/** Hunger (0..100, 100 = starving). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Hunger, Category = "UW|Bio|Biological")
	FGameplayAttributeData Hunger;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Hunger)

	/** Thirst (0..100, 100 = dying of thirst). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Thirst, Category = "UW|Bio|Biological")
	FGameplayAttributeData Thirst;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Thirst)

	/** Fatigue (0..100, 100 = collapsing). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Fatigue, Category = "UW|Bio|Biological")
	FGameplayAttributeData Fatigue;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Fatigue)

	/** Pain (0..100, 100 = unbearable). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Pain, Category = "UW|Bio|Biological")
	FGameplayAttributeData Pain;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Pain)

	/** Core body temperature in °C. 37 = normal human, 35 = hypothermic, 40 = hyperthermic. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_BodyTemperatureC, Category = "UW|Bio|Biological")
	FGameplayAttributeData BodyTemperatureC;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, BodyTemperatureC)

	/** Blood level (0..100, 100 = normal, 0 = exsanguinated). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_BloodLevel, Category = "UW|Bio|Biological")
	FGameplayAttributeData BloodLevel;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, BloodLevel)

	/** Sleep deprivation (0..100, 100 = hallucinating). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_SleepDeprivation, Category = "UW|Bio|Biological")
	FGameplayAttributeData SleepDeprivation;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, SleepDeprivation)

	/** Wetness (0..100, 100 = soaked). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Wetness, Category = "UW|Bio|Biological")
	FGameplayAttributeData Wetness;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Wetness)

	/** Endurance (0..100, depletes with exertion). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Endurance, Category = "UW|Bio|Biological")
	FGameplayAttributeData Endurance;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Endurance)

	/** Oxygen level (0..100, 100 = fully oxygenated). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_OxygenLevel, Category = "UW|Bio|Biological")
	FGameplayAttributeData OxygenLevel;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, OxygenLevel)

	// =========================================================================
	// Psychological
	// =========================================================================

	/** Mood (-100..+100, -100 = breakdown, +100 = ecstatic). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Mood, Category = "UW|Bio|Psychological")
	FGameplayAttributeData Mood;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Mood)

	/** Stress (0..100). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Stress, Category = "UW|Bio|Psychological")
	FGameplayAttributeData Stress;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Stress)

	/** Boredom (0..100). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Boredom, Category = "UW|Bio|Psychological")
	FGameplayAttributeData Boredom;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Boredom)

	/** Unhappiness (0..100). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Unhappiness, Category = "UW|Bio|Psychological")
	FGameplayAttributeData Unhappiness;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Unhappiness)

	/** Panic (0..100). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Panic, Category = "UW|Bio|Psychological")
	FGameplayAttributeData Panic;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Panic)

	// =========================================================================
	// Social
	// =========================================================================

	/** Social need pressure (0..100, 100 = desperate for company). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_SocialNeed, Category = "UW|Bio|Social")
	FGameplayAttributeData SocialNeed;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, SocialNeed)

	/** Loneliness (0..100). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Loneliness, Category = "UW|Bio|Social")
	FGameplayAttributeData Loneliness;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, Loneliness)

	// =========================================================================
	// Substance
	// =========================================================================

	/** Blood alcohol content (0..100, abstract units). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_BloodAlcohol, Category = "UW|Bio|Substance")
	FGameplayAttributeData BloodAlcohol;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, BloodAlcohol)

	/** Stimulant level (0..100). */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_StimulantLevel, Category = "UW|Bio|Substance")
	FGameplayAttributeData StimulantLevel;
	ATTRIBUTE_ACCESSORS(UUWNeedsAttributeSet, StimulantLevel)

protected:
	UFUNCTION() void OnRep_Hunger(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Thirst(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Fatigue(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Pain(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_BodyTemperatureC(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_BloodLevel(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_SleepDeprivation(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Wetness(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Endurance(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_OxygenLevel(const FGameplayAttributeData& OldValue);

	UFUNCTION() void OnRep_Mood(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Stress(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Boredom(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Unhappiness(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Panic(const FGameplayAttributeData& OldValue);

	UFUNCTION() void OnRep_SocialNeed(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_Loneliness(const FGameplayAttributeData& OldValue);

	UFUNCTION() void OnRep_BloodAlcohol(const FGameplayAttributeData& OldValue);
	UFUNCTION() void OnRep_StimulantLevel(const FGameplayAttributeData& OldValue);
};
