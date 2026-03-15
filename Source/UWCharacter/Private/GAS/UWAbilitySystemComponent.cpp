// Copyright NALWorlds Team. All Rights Reserved.

#include "GAS/UWAbilitySystemComponent.h"

UUWAbilitySystemComponent::UUWAbilitySystemComponent()
{
	SetIsReplicatedByDefault(true);
	ReplicationMode = EGameplayEffectReplicationMode::Mixed;
}

FGameplayAbilitySpecHandle UUWAbilitySystemComponent::GrantAbilityOfType(
	TSubclassOf<UGameplayAbility> AbilityClass, int32 Level)
{
	if (!AbilityClass || !IsOwnerActorAuthoritative())
	{
		return FGameplayAbilitySpecHandle();
	}

	FGameplayAbilitySpec Spec(AbilityClass, Level, INDEX_NONE, GetOwnerActor());
	return GiveAbility(Spec);
}

void UUWAbilitySystemComponent::RemoveGrantedAbility(FGameplayAbilitySpecHandle Handle)
{
	if (Handle.IsValid())
	{
		ClearAbility(Handle);
	}
}

bool UUWAbilitySystemComponent::TryActivateAbilityByTag(FGameplayTag AbilityTag)
{
	FGameplayTagContainer TagContainer;
	TagContainer.AddTag(AbilityTag);
	return TryActivateAbilitiesByTag(TagContainer);
}

void UUWAbilitySystemComponent::TrackAbilityForModule(FName ModuleName, FGameplayAbilitySpecHandle Handle)
{
	GFPGrantedAbilities.FindOrAdd(ModuleName).Add(Handle);
}

void UUWAbilitySystemComponent::RemoveAbilitiesFromModule(FName ModuleName)
{
	if (TArray<FGameplayAbilitySpecHandle>* Handles = GFPGrantedAbilities.Find(ModuleName))
	{
		for (const FGameplayAbilitySpecHandle& Handle : *Handles)
		{
			ClearAbility(Handle);
		}
		GFPGrantedAbilities.Remove(ModuleName);
	}
}
