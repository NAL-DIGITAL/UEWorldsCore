// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_Patrol.h"
#include "AI/UWRpaiStateAdapter.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "UWAI.h"

void UUWRpaiTask_Patrol::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !ActionInstigator->GetPawn())
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	UUWRpaiStateAdapter* Adapter = ActionInstigator->GetPawn()->FindComponentByClass<UUWRpaiStateAdapter>();
	if (!Adapter || Adapter->PatrolPoints.Num() == 0)
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	CurrentWaypoint = Adapter->GetNextPatrolPoint();
	const EPathFollowingRequestResult::Type Result = ActionInstigator->MoveToLocation(
		CurrentWaypoint, AcceptanceRadius, true, true, true, false);

	if (Result == EPathFollowingRequestResult::Failed)
	{
		UE_LOG(LogUWAI, Warning, TEXT("UWRpaiTask_Patrol: MoveToLocation failed"));
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	bMoving = true;
}

void UUWRpaiTask_Patrol::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!bMoving || !ActionInstigator) return;

	if (ActionInstigator->GetMoveStatus() != EPathFollowingStatus::Moving)
	{
		bMoving = false;
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
	}
}

void UUWRpaiTask_Patrol::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (ActionInstigator)
	{
		ActionInstigator->StopMovement();
	}
	bMoving = false;
}
