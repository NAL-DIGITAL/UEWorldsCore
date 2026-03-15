// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_Investigate.h"
#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWAIMemoryComponent.h"
#include "AI/UWAITypes.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "UWAI.h"

void UUWRpaiTask_Investigate::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !ActionInstigator->GetPawn())
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	FVector InvestigateLoc = FVector::ZeroVector;
	if (CurrentState)
	{
		CurrentState->GetVector(UWAIStateKeys::InvestigateLocation, InvestigateLoc);
	}

	if (InvestigateLoc.IsZero())
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	Phase = EPhase::Moving;
	InvestigateTimer = 0.0f;

	const EPathFollowingRequestResult::Type Result = ActionInstigator->MoveToLocation(
		InvestigateLoc, AcceptanceRadius, true, true, true, false);

	if (Result == EPathFollowingRequestResult::Failed)
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
	}
}

void UUWRpaiTask_Investigate::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator) return;

	switch (Phase)
	{
	case EPhase::Moving:
		if (ActionInstigator->GetMoveStatus() != EPathFollowingStatus::Moving)
		{
			Phase = EPhase::Investigating;
			InvestigateTimer = 0.0f;
		}
		break;

	case EPhase::Investigating:
		InvestigateTimer += DeltaSeconds;
		if (InvestigateTimer >= InvestigateDuration)
		{
			// Clear investigate memories
			if (APawn* Pawn = ActionInstigator->GetPawn())
			{
				if (UUWAIMemoryComponent* Memory = Pawn->FindComponentByClass<UUWAIMemoryComponent>())
				{
					FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("UW.AI.Memory.InvestigatePoint"), false);
					if (Tag.IsValid())
					{
						TArray<FUWAIMemoryEntry> Entries = Memory->RecallByTag(Tag);
						for (const FUWAIMemoryEntry& Entry : Entries)
						{
							if (Entry.Subject.IsValid())
							{
								Memory->Forget(Entry.Subject.Get());
							}
						}
					}
				}
			}

			Phase = EPhase::Done;
			CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		}
		break;

	default:
		break;
	}
}

void UUWRpaiTask_Investigate::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (ActionInstigator)
	{
		ActionInstigator->StopMovement();
	}
	Phase = EPhase::Done;
}
