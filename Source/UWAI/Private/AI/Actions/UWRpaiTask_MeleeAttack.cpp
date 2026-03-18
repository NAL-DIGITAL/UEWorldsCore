// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_MeleeAttack.h"
#include "AI/UWRpaiStateAdapter.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"

void UUWRpaiTask_MeleeAttack::ReceiveStartActionTask_Implementation(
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

	CooldownTimer = 0.0f;
	ActionInstigator->MoveToActor(TargetActor.Get(), MeleeRange * 0.8f, true, true, true, nullptr, true);
}

void UUWRpaiTask_MeleeAttack::ReceiveUpdateActionTask_Implementation(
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

	if (Dist <= MeleeRange)
	{
		ActionInstigator->StopMovement();
		ActionInstigator->SetFocalPoint(TargetActor->GetActorLocation());

		CooldownTimer -= DeltaSeconds;
		if (CooldownTimer <= 0.0f)
		{
			// Trigger melee attack via combat system
			// Integration with UWWeaponComponent happens in Task 11
			CooldownTimer = AttackCooldown;
		}
	}
	else
	{
		// Re-path to target
		if (ActionInstigator->GetMoveStatus() != EPathFollowingStatus::Moving)
		{
			ActionInstigator->MoveToActor(TargetActor.Get(), MeleeRange * 0.8f, true, true, true, nullptr, true);
		}
	}
}

void UUWRpaiTask_MeleeAttack::ReceiveCancelActionTask_Implementation(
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
