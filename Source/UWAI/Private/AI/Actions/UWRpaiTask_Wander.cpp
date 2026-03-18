// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_Wander.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"

void UUWRpaiTask_Wander::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !CurrentState)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	CurrentState->GetVector(UWAIStateKeys::HomeLocation, HomeLocation);
	bWaiting = false;
	WaitTimer = 0.0f;

	// Pick first wander point immediately
	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn) return;

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(ActionWorld);
	if (!NavSys) return;

	FNavLocation NavLoc;
	if (NavSys->GetRandomReachablePointInRadius(HomeLocation, WanderRadius, NavLoc))
	{
		ActionInstigator->MoveToLocation(NavLoc.Location, 50.0f, true, true, true, true, nullptr, true);
	}
}

void UUWRpaiTask_Wander::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator) return;

	if (bWaiting)
	{
		WaitTimer += DeltaSeconds;
		if (WaitTimer >= CurrentWaitTime)
		{
			bWaiting = false;

			// Pick next wander point
			UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(ActionWorld);
			if (NavSys)
			{
				FNavLocation NavLoc;
				if (NavSys->GetRandomReachablePointInRadius(HomeLocation, WanderRadius, NavLoc))
				{
					ActionInstigator->MoveToLocation(NavLoc.Location, 50.0f, true, true, true, true, nullptr, true);
				}
			}
		}
	}
	else if (ActionInstigator->GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		// Arrived at destination — wait before next wander
		bWaiting = true;
		WaitTimer = 0.0f;
		CurrentWaitTime = FMath::RandRange(WaitTimeMin, WaitTimeMax);
	}
}

void UUWRpaiTask_Wander::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (ActionInstigator)
	{
		ActionInstigator->StopMovement();
	}
}
