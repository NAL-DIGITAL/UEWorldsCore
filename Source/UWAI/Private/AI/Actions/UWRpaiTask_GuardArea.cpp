// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_GuardArea.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"

void UUWRpaiTask_GuardArea::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !CurrentState)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	// Guard at home location
	FVector HomeLoc = FVector::ZeroVector;
	CurrentState->GetVector(UWAIStateKeys::HomeLocation, HomeLoc);
	GuardLocation = HomeLoc;
	ScanTimer = 0.0f;

	APawn* Pawn = ActionInstigator->GetPawn();
	if (Pawn && FVector::Dist(Pawn->GetActorLocation(), GuardLocation) > GuardRadius)
	{
		ActionInstigator->MoveToLocation(GuardLocation, GuardRadius * 0.5f, true, true, true, true, nullptr, true);
	}
}

void UUWRpaiTask_GuardArea::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator) return;

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn) return;

	const float Dist = FVector::Dist(Pawn->GetActorLocation(), GuardLocation);

	if (Dist <= GuardRadius)
	{
		// At guard position — scan surroundings
		ScanTimer += DeltaSeconds;
		if (ScanTimer >= ScanInterval)
		{
			ScanTimer = 0.0f;
			// Rotate to scan — pick a random direction
			const FRotator ScanDir = FRotator(0, FMath::RandRange(0.0f, 360.0f), 0);
			ActionInstigator->SetFocalPoint(Pawn->GetActorLocation() + ScanDir.Vector() * 500.0f);
		}
	}
	else if (ActionInstigator->GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		// Drifted too far — return to post
		ActionInstigator->MoveToLocation(GuardLocation, GuardRadius * 0.5f, true, true, true, true, nullptr, true);
	}

	// Guard task runs indefinitely until planner chooses something else
}

void UUWRpaiTask_GuardArea::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (ActionInstigator)
	{
		ActionInstigator->StopMovement();
		ActionInstigator->ClearFocus(EAIFocusPriority::Gameplay);
	}
}
