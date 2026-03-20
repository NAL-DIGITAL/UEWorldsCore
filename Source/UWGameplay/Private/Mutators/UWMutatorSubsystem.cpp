// Copyright NALWorlds Team. All Rights Reserved.

#include "Mutators/UWMutatorSubsystem.h"
#include "Mutators/UWMutator.h"

bool UUWMutatorSubsystem::ActivateMutator(TSubclassOf<UUWMutator> MutatorClass, AUWGameModeBase* GameMode)
{
	if (!MutatorClass)
	{
		return false;
	}

	// Create a temporary instance to check compatibility
	UUWMutator* NewMutator = NewObject<UUWMutator>(this, MutatorClass);
	if (!NewMutator)
	{
		return false;
	}

	// Check for duplicates
	if (IsMutatorActive(NewMutator->MutatorTag))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMutatorSubsystem: Mutator '%s' already active"),
			*NewMutator->MutatorTag.ToString());
		return false;
	}

	// Check compatibility
	if (HasConflict(NewMutator))
	{
		UE_LOG(LogTemp, Warning, TEXT("UWMutatorSubsystem: Mutator '%s' conflicts with active mutators"),
			*NewMutator->MutatorTag.ToString());
		return false;
	}

	ActiveMutators.Add(NewMutator);
	NewMutator->OnActivated(GameMode);

	UE_LOG(LogTemp, Log, TEXT("UWMutatorSubsystem: Activated mutator '%s'"),
		*NewMutator->MutatorTag.ToString());
	return true;
}

bool UUWMutatorSubsystem::DeactivateMutator(FGameplayTag MutatorTag, AUWGameModeBase* GameMode)
{
	for (int32 i = ActiveMutators.Num() - 1; i >= 0; --i)
	{
		if (ActiveMutators[i] && ActiveMutators[i]->MutatorTag == MutatorTag)
		{
			ActiveMutators[i]->OnDeactivated(GameMode);
			ActiveMutators.RemoveAt(i);
			UE_LOG(LogTemp, Log, TEXT("UWMutatorSubsystem: Deactivated mutator '%s'"),
				*MutatorTag.ToString());
			return true;
		}
	}
	return false;
}

void UUWMutatorSubsystem::DeactivateAll(AUWGameModeBase* GameMode)
{
	for (UUWMutator* Mutator : ActiveMutators)
	{
		if (Mutator)
		{
			Mutator->OnDeactivated(GameMode);
		}
	}
	ActiveMutators.Empty();
}

bool UUWMutatorSubsystem::IsMutatorActive(FGameplayTag MutatorTag) const
{
	for (const UUWMutator* Mutator : ActiveMutators)
	{
		if (Mutator && Mutator->MutatorTag == MutatorTag)
		{
			return true;
		}
	}
	return false;
}

FGameplayTagContainer UUWMutatorSubsystem::GetActiveMutatorTags() const
{
	FGameplayTagContainer Tags;
	for (const UUWMutator* Mutator : ActiveMutators)
	{
		if (Mutator && Mutator->MutatorTag.IsValid())
		{
			Tags.AddTag(Mutator->MutatorTag);
		}
	}
	return Tags;
}

void UUWMutatorSubsystem::NotifyPlayerSpawned(AUWCharacter* Character)
{
	for (UUWMutator* Mutator : ActiveMutators)
	{
		if (Mutator)
		{
			Mutator->OnPlayerSpawned(Character);
		}
	}
}

void UUWMutatorSubsystem::ModifyDamage(float& Damage, const FGameplayTagContainer& DamageTags)
{
	for (UUWMutator* Mutator : ActiveMutators)
	{
		if (Mutator)
		{
			Mutator->ModifyDamage(Damage, DamageTags);
		}
	}
}

bool UUWMutatorSubsystem::HasConflict(const UUWMutator* NewMutator) const
{
	for (const UUWMutator* Existing : ActiveMutators)
	{
		if (!NewMutator->IsCompatibleWith(Existing))
		{
			return true;
		}
	}
	return false;
}
