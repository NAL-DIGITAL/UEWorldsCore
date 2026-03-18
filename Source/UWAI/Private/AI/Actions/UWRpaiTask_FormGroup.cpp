// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_FormGroup.h"
#include "AI/UWNPCGroupSubsystem.h"
#include "Core/RpaiState.h"
#include "AIController.h"

void UUWRpaiTask_FormGroup::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !ActionWorld)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	// Group formation is managed by UWNPCGroupSubsystem.
	// This task queries for nearby compatible groups and requests join.
	// Full NPC handle integration happens in Task 11.
	// For now, complete as a no-op placeholder that compiles.
	CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
}

void UUWRpaiTask_FormGroup::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
}

void UUWRpaiTask_FormGroup::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
}
