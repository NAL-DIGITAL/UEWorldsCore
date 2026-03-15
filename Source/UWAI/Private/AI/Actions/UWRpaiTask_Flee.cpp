// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_Flee.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "UWAI.h"

void UUWRpaiTask_Flee::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !ActionInstigator->GetPawn() || !CurrentState)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	const FVector PawnLocation = ActionInstigator->GetPawn()->GetActorLocation();

	FVector ThreatLocation = FVector::ZeroVector;
	CurrentState->GetVector(UWAIStateKeys::TargetLocation, ThreatLocation);
	if (ThreatLocation.IsZero())
	{
		ThreatLocation = PawnLocation + FMath::VRand() * FleeDistance;
	}

	const FVector FleeDirection = (PawnLocation - ThreatLocation).GetSafeNormal();
	const FVector FleeTarget = PawnLocation + FleeDirection * FleeDistance;

	// Project onto navmesh
	FNavLocation NavLoc;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(ActionWorld);
	FVector FinalTarget = FleeTarget;
	if (NavSys && NavSys->ProjectPointToNavigation(FleeTarget, NavLoc, FVector(500.0f, 500.0f, 250.0f)))
	{
		FinalTarget = NavLoc.Location;
	}

	const EPathFollowingRequestResult::Type Result = ActionInstigator->MoveToLocation(
		FinalTarget, 50.0f, true, true, true, false);

	if (Result == EPathFollowingRequestResult::Failed)
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	bMoving = true;
}

void UUWRpaiTask_Flee::ReceiveUpdateActionTask_Implementation(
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

void UUWRpaiTask_Flee::ReceiveCancelActionTask_Implementation(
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
