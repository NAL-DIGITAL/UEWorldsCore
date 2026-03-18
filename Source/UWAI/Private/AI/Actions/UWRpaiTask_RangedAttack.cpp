// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_RangedAttack.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"

void UUWRpaiTask_RangedAttack::ReceiveStartActionTask_Implementation(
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

	FireTimer = 0.0f;
}

void UUWRpaiTask_RangedAttack::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !TargetActor.IsValid())
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn) return;

	const float Dist = FVector::Dist(Pawn->GetActorLocation(), TargetActor->GetActorLocation());

	// Too close — back away
	if (Dist < MinRange)
	{
		const FVector AwayDir = (Pawn->GetActorLocation() - TargetActor->GetActorLocation()).GetSafeNormal();
		const FVector RetreatPos = Pawn->GetActorLocation() + AwayDir * (PreferredRange - Dist);
		ActionInstigator->MoveToLocation(RetreatPos, 50.0f, true, true, true, true, nullptr, true);
	}
	// In range — shoot
	else if (Dist <= PreferredRange * 1.2f)
	{
		ActionInstigator->StopMovement();
		ActionInstigator->SetFocalPoint(TargetActor->GetActorLocation());

		FireTimer -= DeltaSeconds;
		if (FireTimer <= 0.0f)
		{
			// Fire via weapon component — integrated in Task 11
			FireTimer = FireRate;
		}
	}
	// Too far — move closer
	else
	{
		if (ActionInstigator->GetMoveStatus() != EPathFollowingStatus::Moving)
		{
			ActionInstigator->MoveToActor(TargetActor.Get(), PreferredRange, true, true, true, nullptr, true);
		}
	}
}

void UUWRpaiTask_RangedAttack::ReceiveCancelActionTask_Implementation(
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
