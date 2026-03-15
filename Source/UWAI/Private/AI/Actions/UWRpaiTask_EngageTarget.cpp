// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_EngageTarget.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "UWAI.h"

void UUWRpaiTask_EngageTarget::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !CurrentState)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	UObject* TargetObj = nullptr;
	CurrentState->GetObject(UWAIStateKeys::TargetActor, TargetObj);
	TargetActor = Cast<AActor>(TargetObj);

	if (!TargetActor.IsValid())
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	ActionInstigator->MoveToActor(TargetActor.Get(), EngageDistance, true, true, true, nullptr, true);
	ReEvalTimer = 0.0f;
}

void UUWRpaiTask_EngageTarget::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator) return;

	if (!TargetActor.IsValid())
	{
		ActionInstigator->StopMovement();
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn) return;

	const float DistToTarget = FVector::Dist(
		Pawn->GetActorLocation(), TargetActor->GetActorLocation());

	if (DistToTarget <= EngageDistance)
	{
		ActionInstigator->StopMovement();
		ActionInstigator->SetFocalPoint(TargetActor->GetActorLocation());
	}
	else
	{
		ReEvalTimer += DeltaSeconds;
		if (ReEvalTimer >= ReEvaluateInterval)
		{
			ReEvalTimer = 0.0f;
			if (ActionInstigator->GetMoveStatus() != EPathFollowingStatus::Moving)
			{
				ActionInstigator->MoveToActor(TargetActor.Get(), EngageDistance, true, true, true, nullptr, true);
			}
		}
	}
}

void UUWRpaiTask_EngageTarget::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (ActionInstigator)
	{
		ActionInstigator->StopMovement();
		ActionInstigator->ClearFocus(EAIFocusPriority::Gameplay);
	}
	TargetActor.Reset();
}
