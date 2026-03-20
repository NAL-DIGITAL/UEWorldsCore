// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_JoinSmartLocation.h"
#include "AI/UWSmartLocation.h"
#include "AI/UWSmartLocationSubsystem.h"
#include "AI/UWAmbientRuleSet.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "UWAI.h"

// =============================================================================
// Start — scan for a location and begin moving to it
// =============================================================================

void UUWRpaiTask_JoinSmartLocation::ReceiveStartActionTask_Implementation(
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

	TargetLocation = nullptr;
	bJoined = false;
	RescanTimer = 0.0f;

	if (ScanForLocation(ActionInstigator, ActionWorld))
	{
		// Found a location — move to it
		const EPathFollowingRequestResult::Type Result = ActionInstigator->MoveToActor(
			TargetLocation.Get(), ArrivalDistance, true, true, true, nullptr, true);

		if (Result == EPathFollowingRequestResult::Failed)
		{
			UE_LOG(LogUWAI, Warning, TEXT("UWRpaiTask_JoinSmartLocation: MoveToActor failed for [%s]"),
				*TargetLocation->GetName());
			TargetLocation = nullptr;
			// Will retry via rescan in Update
		}
	}
	else
	{
		UE_LOG(LogUWAI, Verbose, TEXT("UWRpaiTask_JoinSmartLocation: No Smart Location found nearby, will rescan."));
	}
}

// =============================================================================
// Update — handle movement, arrival, joining, and monitoring
// =============================================================================

void UUWRpaiTask_JoinSmartLocation::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator) return;

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn) return;

	// === Already joined — monitor the location ===
	if (bJoined)
	{
		AUWSmartLocation* Location = TargetLocation.Get();

		// Location destroyed or script stopped — we're done here
		if (!Location || !Location->IsScriptActive())
		{
			UE_LOG(LogUWAI, Verbose, TEXT("UWRpaiTask_JoinSmartLocation: Location deactivated, completing."));
			bJoined = false;
			TargetLocation = nullptr;
			CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
			return;
		}

		// Otherwise stay — the Smart Location's rule system drives actions
		return;
	}

	// === Have a target but haven't joined yet — check arrival ===
	if (TargetLocation.IsValid())
	{
		AUWSmartLocation* Location = TargetLocation.Get();

		// Location died or deactivated while we were moving to it
		if (!Location || !Location->IsScriptActive()
			|| Location->GetParticipantCount() >= Location->MaxParticipants)
		{
			TargetLocation = nullptr;
			ActionInstigator->StopMovement();
			// Fall through to rescan below
		}
		else if (ActionInstigator->GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			// Arrived at location — attempt to join
			if (TryJoin(Pawn))
			{
				bJoined = true;
				UE_LOG(LogUWAI, Log, TEXT("UWRpaiTask_JoinSmartLocation: Joined [%s]"),
					*Location->GetName());
				return;
			}
			else
			{
				// Join failed (role full, rejected, etc.) — find another
				UE_LOG(LogUWAI, Verbose, TEXT("UWRpaiTask_JoinSmartLocation: Join failed at [%s], rescanning."),
					*Location->GetName());
				TargetLocation = nullptr;
			}
		}
		else
		{
			// Still moving — nothing to do
			return;
		}
	}

	// === No target — rescan periodically ===
	RescanTimer += DeltaSeconds;
	if (RescanTimer >= RescanInterval)
	{
		RescanTimer = 0.0f;

		if (ScanForLocation(ActionInstigator, ActionWorld))
		{
			const EPathFollowingRequestResult::Type Result = ActionInstigator->MoveToActor(
				TargetLocation.Get(), ArrivalDistance, true, true, true, nullptr, true);

			if (Result == EPathFollowingRequestResult::Failed)
			{
				UE_LOG(LogUWAI, Warning, TEXT("UWRpaiTask_JoinSmartLocation: MoveToActor failed after rescan."));
				TargetLocation = nullptr;
			}
		}
	}
}

// =============================================================================
// Cancel — leave the location, stop movement
// =============================================================================

void UUWRpaiTask_JoinSmartLocation::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (bJoined)
	{
		if (AUWSmartLocation* Location = TargetLocation.Get())
		{
			if (APawn* Pawn = ActionInstigator ? ActionInstigator->GetPawn() : nullptr)
			{
				Location->RemoveParticipant(Pawn);
			}
		}
		bJoined = false;
	}

	if (ActionInstigator)
	{
		ActionInstigator->StopMovement();
		ActionInstigator->ClearFocus(EAIFocusPriority::Gameplay);
	}

	TargetLocation = nullptr;
}

// =============================================================================
// ScanForLocation — find the closest available Smart Location
// =============================================================================

bool UUWRpaiTask_JoinSmartLocation::ScanForLocation(AAIController* ActionInstigator, UWorld* ActionWorld)
{
	if (!ActionInstigator || !ActionWorld) return false;

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn) return false;

	UUWSmartLocationSubsystem* Subsystem = ActionWorld->GetSubsystem<UUWSmartLocationSubsystem>();
	if (!Subsystem) return false;

	const FVector PawnLocation = Pawn->GetActorLocation();

	TArray<AUWSmartLocation*> Nearby = Subsystem->FindLocationsNearby(
		PawnLocation, ScanRadius, LocationFilterTags);

	// Filter: active script and available capacity
	Nearby.RemoveAll([](const AUWSmartLocation* Loc)
	{
		return !Loc || !Loc->IsScriptActive() || Loc->GetParticipantCount() >= Loc->MaxParticipants;
	});

	if (Nearby.Num() == 0) return false;

	// Sort by distance (closest first)
	Nearby.Sort([&PawnLocation](const AUWSmartLocation& A, const AUWSmartLocation& B)
	{
		return FVector::DistSquared(PawnLocation, A.GetActorLocation())
			< FVector::DistSquared(PawnLocation, B.GetActorLocation());
	});

	TargetLocation = Nearby[0];
	return true;
}

// =============================================================================
// TryJoin — attempt to add this NPC as a participant
// =============================================================================

bool UUWRpaiTask_JoinSmartLocation::TryJoin(AActor* NPC)
{
	AUWSmartLocation* Location = TargetLocation.Get();
	if (!Location || !NPC) return false;

	// If a preferred role is set, try that first
	if (PreferredRoleTag.IsValid())
	{
		return Location->AddParticipant(NPC, PreferredRoleTag);
	}

	// No preferred role — try each role defined in the RuleSet
	if (Location->RuleSet)
	{
		for (const FUWAmbientRole& Role : Location->RuleSet->Roles)
		{
			if (Location->AddParticipant(NPC, Role.RoleTag))
			{
				return true;
			}
		}
	}

	// Last resort: try with an empty role tag (location may accept generic participants)
	return Location->AddParticipant(NPC, FGameplayTag());
}
