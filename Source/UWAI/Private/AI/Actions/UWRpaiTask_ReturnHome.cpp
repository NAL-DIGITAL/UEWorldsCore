// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_ReturnHome.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "UWAI.h"

void UUWRpaiTask_ReturnHome::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !ActionInstigator->GetPawn())
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	UUWRpaiStateAdapter* Adapter = ActionInstigator->GetPawn()->FindComponentByClass<UUWRpaiStateAdapter>();
	const FVector Home = Adapter ? Adapter->HomeLocation : ActionInstigator->GetPawn()->GetActorLocation();

	const EPathFollowingRequestResult::Type Result = ActionInstigator->MoveToLocation(
		Home, AcceptanceRadius, true, true, true, false);

	if (Result == EPathFollowingRequestResult::Failed)
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	bMoving = true;
}

void UUWRpaiTask_ReturnHome::ReceiveUpdateActionTask_Implementation(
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

void UUWRpaiTask_ReturnHome::ReceiveCancelActionTask_Implementation(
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
