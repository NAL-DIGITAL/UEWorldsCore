// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_CoverShoot.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"

void UUWRpaiTask_CoverShoot::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !CurrentState)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	bPeeking = true;
	StateTimer = 0.0f;
	FireTimer = 0.0f;

	// Face the target while in cover
	UObject* TargetObj = nullptr;
	CurrentState->GetObject(UWAIStateKeys::TargetActor, TargetObj);
	AActor* Target = Cast<AActor>(TargetObj);
	if (Target)
	{
		ActionInstigator->SetFocus(Target, EAIFocusPriority::Gameplay);
	}
}

void UUWRpaiTask_CoverShoot::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator) return;

	StateTimer += DeltaSeconds;

	if (bPeeking)
	{
		// Peeking — fire at intervals
		FireTimer += DeltaSeconds;
		if (FireTimer >= FireRate)
		{
			FireTimer = 0.0f;
			// Actual shot logic delegated to GAS ability or weapon system.
			// This task handles the timing and state transitions.
		}

		if (StateTimer >= PeekDuration)
		{
			// Duck back into cover
			bPeeking = false;
			StateTimer = 0.0f;
			ActionInstigator->ClearFocus(EAIFocusPriority::Gameplay);
		}
	}
	else
	{
		// Hiding — wait before peeking again
		if (StateTimer >= HideDuration)
		{
			bPeeking = true;
			StateTimer = 0.0f;
			FireTimer = 0.0f;

			// Re-acquire target focus
			UObject* ReTargetObj = nullptr;
			if (CurrentState)
			{
				CurrentState->GetObject(UWAIStateKeys::TargetActor, ReTargetObj);
			}
			AActor* ReTarget = Cast<AActor>(ReTargetObj);
			if (ReTarget)
			{
				ActionInstigator->SetFocus(ReTarget, EAIFocusPriority::Gameplay);
			}
		}
	}

	// Task runs until planner cancels or target is lost
}

void UUWRpaiTask_CoverShoot::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (ActionInstigator)
	{
		ActionInstigator->ClearFocus(EAIFocusPriority::Gameplay);
	}
}
