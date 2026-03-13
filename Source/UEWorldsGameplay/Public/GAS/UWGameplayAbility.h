// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "UWGameplayAbility.generated.h"

class AUWCharacter;
class UUWAbilitySystemComponent;

UCLASS(Abstract)
class UEWORLDSGAMEPLAY_API UUWGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UUWGameplayAbility();

	/** Tag that identifies this ability for activation via TryActivateAbilityByTag */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Ability")
	FGameplayTag AbilityIdentifierTag;

	/** Module that owns this ability (for GFP cleanup) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Ability")
	FName OwningModuleName;

protected:
	UFUNCTION(BlueprintCallable, Category = "UW|Ability")
	AUWCharacter* GetUWCharacter() const;

	UFUNCTION(BlueprintCallable, Category = "UW|Ability")
	UUWAbilitySystemComponent* GetUWAbilitySystemComponent() const;
};
