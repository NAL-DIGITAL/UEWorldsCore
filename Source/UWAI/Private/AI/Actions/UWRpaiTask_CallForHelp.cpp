// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_CallForHelp.h"
#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWAISignalSubsystem.h"
#include "AI/UWNPCTags.h"
#include "Core/RpaiState.h"
#include "AIController.h"

void UUWRpaiTask_CallForHelp::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !ActionWorld)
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

	// Broadcast CallForHelp signal
	if (UUWAISignalSubsystem* SignalBus = ActionWorld->GetSubsystem<UUWAISignalSubsystem>())
	{
		FUWAISignal Signal;
		Signal.SignalType = UWTags::AI_Signal_CallForHelp;
		Signal.Location = Pawn->GetActorLocation();
		Signal.Radius = SignalRadius;
		Signal.Intensity = 1.0f;
		Signal.RelatedActor = Pawn;
		SignalBus->BroadcastSignal(Signal);
	}

	// One-shot — complete immediately
	CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
}

void UUWRpaiTask_CallForHelp::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	// Should not reach here — task completes in Start
	CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
}

void UUWRpaiTask_CallForHelp::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
}
