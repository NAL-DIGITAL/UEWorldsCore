// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_MeleeAttack.h"
#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWAttackManagerSubsystem.h"
#include "AI/UWAttackManagerTypes.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "UWAI.h"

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

	bHasAttackPermission = false;
	CooldownTimer = 0.0f;
	RetryTimer = 0.0f;

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	UUWAttackManagerSubsystem* AttackMgr = ActionWorld ? ActionWorld->GetSubsystem<UUWAttackManagerSubsystem>() : nullptr;
	if (AttackMgr)
	{
		bHasAttackPermission = AttackMgr->RequestAttack(Pawn, TargetActor.Get(), AttackWeight);
		if (bHasAttackPermission)
		{
			UE_LOG(LogUWAI, Verbose, TEXT("MeleeAttack: %s granted attack permission on start"), *Pawn->GetName());
		}
		else
		{
			UE_LOG(LogUWAI, Verbose, TEXT("MeleeAttack: %s denied attack permission, will retry"), *Pawn->GetName());
		}
	}

	const float Dist = FVector::Dist(Pawn->GetActorLocation(), TargetActor->GetActorLocation());
	if (Dist > MeleeRange)
	{
		ActionInstigator->MoveToActor(TargetActor.Get(), MeleeRange * 0.8f, true, true, true, nullptr, true);
	}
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

	UUWAttackManagerSubsystem* AttackMgr = ActionWorld ? ActionWorld->GetSubsystem<UUWAttackManagerSubsystem>() : nullptr;

	if (Dist <= MeleeRange)
	{
		ActionInstigator->StopMovement();
		ActionInstigator->SetFocalPoint(TargetActor->GetActorLocation());

		CooldownTimer -= DeltaSeconds;

		if (!bHasAttackPermission)
		{
			RetryTimer -= DeltaSeconds;
			if (RetryTimer <= 0.0f)
			{
				RetryTimer = RetryInterval;
				if (AttackMgr)
				{
					bHasAttackPermission = AttackMgr->RequestAttack(Pawn, TargetActor.Get(), AttackWeight);
					if (bHasAttackPermission)
					{
						UE_LOG(LogUWAI, Verbose, TEXT("MeleeAttack: %s acquired attack permission on retry"), *Pawn->GetName());
					}
				}
				else
				{
					bHasAttackPermission = true;
				}
			}
			return;
		}

		if (CooldownTimer <= 0.0f)
		{
			CooldownTimer = AttackCooldown;

			if (AttackMgr)
			{
				AttackMgr->ReleaseAttack(Pawn, TargetActor.Get());
				bHasAttackPermission = false;
				UE_LOG(LogUWAI, Verbose, TEXT("MeleeAttack: %s executed attack, released permission"), *Pawn->GetName());
			}
		}
	}
	else
	{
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

	if (bHasAttackPermission && TargetActor.IsValid())
	{
		APawn* Pawn = ActionInstigator ? ActionInstigator->GetPawn() : nullptr;
		UUWAttackManagerSubsystem* AttackMgr = ActionWorld ? ActionWorld->GetSubsystem<UUWAttackManagerSubsystem>() : nullptr;
		if (AttackMgr && Pawn)
		{
			AttackMgr->ReleaseAttack(Pawn, TargetActor.Get());
			UE_LOG(LogUWAI, Verbose, TEXT("MeleeAttack: %s released attack permission on cancel"), *Pawn->GetName());
		}
		bHasAttackPermission = false;
	}

	TargetActor.Reset();
}
