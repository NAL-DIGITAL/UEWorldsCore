// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "UObject/Interface.h"
#include "Types/UWDamageTypes.h"
#include "UWDamageable.generated.h"

UINTERFACE(BlueprintType, MinimalAPI)
class UUWDamageable : public UInterface { GENERATED_BODY() };

class UEWORLDSCORE_API IUWDamageable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Damage")
	float ApplyDamage(const FUWDamageContext& Context);
	virtual float ApplyDamage_Implementation(const FUWDamageContext& Context) { return 0.0f; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Damage")
	float GetResistance(FGameplayTag DamageType) const;
	virtual float GetResistance_Implementation(FGameplayTag DamageType) const { return 0.0f; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Damage")
	FGameplayTag GetHitZone(FName BoneName) const;
	virtual FGameplayTag GetHitZone_Implementation(FName BoneName) const { return FGameplayTag(); }
};
