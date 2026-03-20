// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_EngageTarget.h"
#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWAttackManagerSubsystem.h"
#include "AI/UWAttackManagerTypes.h"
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

	bHasSlot = false;
	ReEvalTimer = 0.0f;

	UUWAttackManagerSubsystem* AttackMgr = ActionWorld ? ActionWorld->GetSubsystem<UUWAttackManagerSubsystem>() : nullptr;
	if (!AttackMgr)
	{
		UE_LOG(LogUWAI, Warning, TEXT("EngageTarget: No AttackManagerSubsystem, falling back to direct movement"));
		ActionInstigator->MoveToActor(TargetActor.Get(), EngageDistance, true, true, true, nullptr, true);
		return;
	}

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	const EUWSlotResult Result = AttackMgr->RequestSlot(Pawn, TargetActor.Get(), GridWeight);

	switch (Result)
	{
	case EUWSlotResult::Granted:
		{
			bHasSlot = true;
			const FVector SlotPos = AttackMgr->GetSlotPosition(Pawn, TargetActor.Get());
			ActionInstigator->MoveToLocation(SlotPos, SlotArrivalTolerance, true, true, true, true, nullptr, true);
			UE_LOG(LogUWAI, Verbose, TEXT("EngageTarget: %s granted slot, moving to position"), *Pawn->GetName());
		}
		break;

	case EUWSlotResult::Denied_Distance:
		ActionInstigator->MoveToActor(TargetActor.Get(), EngageDistance, true, true, true, nullptr, true);
		UE_LOG(LogUWAI, Verbose, TEXT("EngageTarget: %s denied (distance), approaching target"), *Pawn->GetName());
		break;

	case EUWSlotResult::Denied_Full:
	case EUWSlotResult::Denied_Locked:
		ActionInstigator->MoveToActor(TargetActor.Get(), EngageDistance * 1.5f, true, true, true, nullptr, true);
		UE_LOG(LogUWAI, Verbose, TEXT("EngageTarget: %s denied (full/locked), waiting nearby"), *Pawn->GetName());
		break;
	}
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

	UUWAttackManagerSubsystem* AttackMgr = ActionWorld ? ActionWorld->GetSubsystem<UUWAttackManagerSubsystem>() : nullptr;

	if (!AttackMgr)
	{
		const float DistToTarget = FVector::Dist(Pawn->GetActorLocation(), TargetActor->GetActorLocation());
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
		return;
	}

	if (!bHasSlot)
	{
		ReEvalTimer += DeltaSeconds;
		if (ReEvalTimer >= ReEvaluateInterval)
		{
			ReEvalTimer = 0.0f;

			const EUWSlotResult Result = AttackMgr->RequestSlot(Pawn, TargetActor.Get(), GridWeight);

			if (Result == EUWSlotResult::Granted)
			{
				bHasSlot = true;
				const FVector SlotPos = AttackMgr->GetSlotPosition(Pawn, TargetActor.Get());
				ActionInstigator->MoveToLocation(SlotPos, SlotArrivalTolerance, true, true, true, true, nullptr, true);
				UE_LOG(LogUWAI, Verbose, TEXT("EngageTarget: %s acquired slot on retry"), *Pawn->GetName());
			}
			else if (Result == EUWSlotResult::Denied_Distance)
			{
				if (ActionInstigator->GetMoveStatus() != EPathFollowingStatus::Moving)
				{
					ActionInstigator->MoveToActor(TargetActor.Get(), EngageDistance, true, true, true, nullptr, true);
				}
			}
		}
		return;
	}

	const FVector SlotPos = AttackMgr->GetSlotPosition(Pawn, TargetActor.Get());
	const float DistToSlot = FVector::Dist(Pawn->GetActorLocation(), SlotPos);

	if (DistToSlot <= SlotArrivalTolerance)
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
			const FVector UpdatedSlotPos = AttackMgr->GetSlotPosition(Pawn, TargetActor.Get());
			ActionInstigator->MoveToLocation(UpdatedSlotPos, SlotArrivalTolerance, true, true, true, true, nullptr, true);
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

	if (bHasSlot && TargetActor.IsValid())
	{
		APawn* Pawn = ActionInstigator ? ActionInstigator->GetPawn() : nullptr;
		UUWAttackManagerSubsystem* AttackMgr = ActionWorld ? ActionWorld->GetSubsystem<UUWAttackManagerSubsystem>() : nullptr;
		if (AttackMgr && Pawn)
		{
			AttackMgr->ReleaseSlot(Pawn, TargetActor.Get());
			UE_LOG(LogUWAI, Verbose, TEXT("EngageTarget: %s released slot on cancel"), *Pawn->GetName());
		}
		bHasSlot = false;
	}

	TargetActor.Reset();
}
