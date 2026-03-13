// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "UObject/Interface.h"
#include "GameplayTagContainer.h"
#include "UWEquippable.generated.h"

UINTERFACE(BlueprintType, MinimalAPI)
class UUWEquippable : public UInterface { GENERATED_BODY() };

class UEWORLDSCORE_API IUWEquippable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Equipment")
	bool Equip(AActor* OwnerActor, FGameplayTag SlotTag);
	virtual bool Equip_Implementation(AActor* OwnerActor, FGameplayTag SlotTag) { return false; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Equipment")
	bool Unequip();
	virtual bool Unequip_Implementation() { return false; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW|Equipment")
	FGameplayTagContainer GetCompatibleSlots() const;
	virtual FGameplayTagContainer GetCompatibleSlots_Implementation() const { return FGameplayTagContainer(); }
};
