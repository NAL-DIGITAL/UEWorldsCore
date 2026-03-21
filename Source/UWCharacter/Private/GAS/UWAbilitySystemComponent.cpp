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

// ========== Input Bridge ==========

void UUWAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid()) return;

	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			InputPressedSpecHandles.AddUnique(Spec.Handle);
			InputHeldSpecHandles.AddUnique(Spec.Handle);
		}
	}
}

void UUWAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid()) return;

	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			InputReleasedSpecHandles.AddUnique(Spec.Handle);
			InputHeldSpecHandles.Remove(Spec.Handle);
		}
	}
}

void UUWAbilitySystemComponent::ProcessAbilityInput()
{
	// Process pressed inputs
	for (const FGameplayAbilitySpecHandle& Handle : InputPressedSpecHandles)
	{
		if (FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle))
		{
			if (Spec->Ability)
			{
				Spec->InputPressed = true;

				if (Spec->IsActive())
				{
					AbilitySpecInputPressed(*Spec);
				}
				else
				{
					TryActivateAbility(Handle);
				}
			}
		}
	}

	// Process released inputs
	for (const FGameplayAbilitySpecHandle& Handle : InputReleasedSpecHandles)
	{
		if (FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle))
		{
			if (Spec->Ability)
			{
				Spec->InputPressed = false;

				if (Spec->IsActive())
				{
					AbilitySpecInputReleased(*Spec);
				}
			}
		}
	}

	InputPressedSpecHandles.Reset();
	InputReleasedSpecHandles.Reset();
}

// ========== Ability Queue ==========

void UUWAbilitySystemComponent::QueueAbilityByTag(FGameplayTag AbilityTag)
{
	if (!bAbilityQueueEnabled || !AbilityTag.IsValid())
	{
		return;
	}

	QueuedAbilityTag = AbilityTag;
	QueuedAbilityTimestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
}

void UUWAbilitySystemComponent::ClearAbilityQueue()
{
	QueuedAbilityTag = FGameplayTag();
	QueuedAbilityTimestamp = 0.0f;
}

void UUWAbilitySystemComponent::NotifyAbilityEnded(FGameplayAbilitySpecHandle Handle, UGameplayAbility* Ability, bool bWasCancelled)
{
	Super::NotifyAbilityEnded(Handle, Ability, bWasCancelled);

	// Process queued ability
	if (bAbilityQueueEnabled && QueuedAbilityTag.IsValid())
	{
		float CurrentTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		float TimeSinceQueued = CurrentTime - QueuedAbilityTimestamp;

		if (TimeSinceQueued <= AbilityQueueWindow)
		{
			FGameplayTag TagToActivate = QueuedAbilityTag;
			ClearAbilityQueue();
			TryActivateAbilityByTag(TagToActivate);
		}
		else
		{
			// Queue expired
			ClearAbilityQueue();
		}
	}
}
