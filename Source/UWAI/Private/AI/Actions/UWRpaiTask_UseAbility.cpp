// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_UseAbility.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"

void UUWRpaiTask_UseAbility::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	bAbilityActivated = false;

	// Try to activate ability via GAS
	if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Pawn))
	{
		if (UAbilitySystemComponent* ASC = ASI->GetAbilitySystemComponent())
		{
			FGameplayTagContainer AbilityTags;
			AbilityTags.AddTag(AbilityTag);
			bAbilityActivated = ASC->TryActivateAbilitiesByTag(AbilityTags);
		}
	}

	if (!bAbilityActivated)
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
	}
}

void UUWRpaiTask_UseAbility::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	// Ability is fire-and-forget — complete immediately after activation
	if (bAbilityActivated)
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
	}
}

void UUWRpaiTask_UseAbility::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	bAbilityActivated = false;
}
