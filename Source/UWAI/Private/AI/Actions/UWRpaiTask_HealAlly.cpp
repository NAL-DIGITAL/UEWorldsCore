// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_HealAlly.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"

void UUWRpaiTask_HealAlly::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !ActionInstigator->GetPawn())
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	// Find nearest low-health ally via group subsystem — integrated in Task 11.
	// For now, use ActionTargetActor as the heal target if provided.
	AllyActor = ActionTargetActor;

	if (!AllyActor.IsValid())
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	ActionInstigator->MoveToActor(AllyActor.Get(), HealRange * 0.8f, true, true, true, nullptr, true);
}

void UUWRpaiTask_HealAlly::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !AllyActor.IsValid())
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn) return;

	const float Dist = FVector::Dist(Pawn->GetActorLocation(), AllyActor->GetActorLocation());
	if (Dist <= HealRange)
	{
		// In heal range — trigger heal ability via GAS
		ActionInstigator->StopMovement();
		// Actual heal logic integrated in Task 11
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
	}
	else if (ActionInstigator->GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		ActionInstigator->MoveToActor(AllyActor.Get(), HealRange * 0.8f, true, true, true, nullptr, true);
	}
}

void UUWRpaiTask_HealAlly::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (ActionInstigator)
	{
		ActionInstigator->StopMovement();
	}
	AllyActor.Reset();
}
