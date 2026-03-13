// Copyright NALWorlds Team. All Rights Reserved.

#include "GAS/UWGameplayAbility.h"
#include "Character/UWCharacter.h"
#include "GAS/UWAbilitySystemComponent.h"

UUWGameplayAbility::UUWGameplayAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

AUWCharacter* UUWGameplayAbility::GetUWCharacter() const
{
	return Cast<AUWCharacter>(GetAvatarActorFromActorInfo());
}

UUWAbilitySystemComponent* UUWGameplayAbility::GetUWAbilitySystemComponent() const
{
	return Cast<UUWAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
}
