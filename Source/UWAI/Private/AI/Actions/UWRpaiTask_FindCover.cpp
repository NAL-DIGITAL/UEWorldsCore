// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_FindCover.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"

void UUWRpaiTask_FindCover::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !CurrentState)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	// Get threat direction from target
	UObject* TargetObj = nullptr;
	CurrentState->GetObject(UWAIStateKeys::TargetActor, TargetObj);
	AActor* Target = Cast<AActor>(TargetObj);

	const FVector PawnLoc = Pawn->GetActorLocation();
	FVector ThreatDir = FVector::ForwardVector;
	if (Target)
	{
		ThreatDir = (Target->GetActorLocation() - PawnLoc).GetSafeNormal();
	}

	// Find cover: NavMesh point behind geometry relative to threat
	// Simple approach: sample points in semicircle away from threat
	bFoundCover = false;
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(ActionWorld);
	if (!NavSys)
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	const FVector AwayFromThreat = -ThreatDir;
	for (int32 i = 0; i < 8; ++i)
	{
		const float Angle = (static_cast<float>(i) / 8.0f - 0.5f) * UE_PI;
		const FVector Dir = AwayFromThreat.RotateAngleAxis(FMath::RadiansToDegrees(Angle), FVector::UpVector);
		const FVector TestPoint = PawnLoc + Dir * SearchRadius * 0.6f;

		FNavLocation NavLoc;
		if (NavSys->ProjectPointToNavigation(TestPoint, NavLoc, FVector(200.0f)))
		{
			// Check line of sight from threat to this cover point
			FHitResult Hit;
			if (ActionWorld->LineTraceSingleByChannel(Hit, Target ? Target->GetActorLocation() : PawnLoc + ThreatDir * 1000.0f,
				NavLoc.Location + FVector(0, 0, 50.0f), ECC_WorldStatic))
			{
				// Blocked — this is cover
				CoverLocation = NavLoc.Location;
				bFoundCover = true;
				break;
			}
		}
	}

	if (bFoundCover)
	{
		ActionInstigator->MoveToLocation(CoverLocation, AcceptanceRadius, true, true, true, true, nullptr, true);
	}
	else
	{
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
	}
}

void UUWRpaiTask_FindCover::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator) return;

	if (bFoundCover)
	{
		APawn* Pawn = ActionInstigator->GetPawn();
		if (Pawn && FVector::Dist(Pawn->GetActorLocation(), CoverLocation) <= AcceptanceRadius)
		{
			CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		}
		else if (ActionInstigator->GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			// Path failed
			CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		}
	}
}

void UUWRpaiTask_FindCover::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (ActionInstigator)
	{
		ActionInstigator->StopMovement();
	}
	bFoundCover = false;
}
