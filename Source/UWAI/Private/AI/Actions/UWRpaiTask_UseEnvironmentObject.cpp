// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_UseEnvironmentObject.h"
#include "AI/UWAffordanceRule.h"
#include "AI/UWRpaiStateAdapter.h"
#include "AI/UWNPCTags.h"
#include "Core/RpaiState.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Kismet/KismetSystemLibrary.h"
#include "GameplayTagAssetInterface.h"

void UUWRpaiTask_UseEnvironmentObject::ReceiveStartActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator || !ActionWorld || !AffordanceRules)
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

	// Build NPC condition tags from current state
	FGameplayTagContainer NPCConditions;
	bool bInCombat = false;
	if (CurrentState)
	{
		CurrentState->GetBool(UWAIStateKeys::IsInCombat, bInCombat);
	}
	if (bInCombat)
	{
		NPCConditions.AddTag(UWTags::AI_State_Combat.GetTag());
	}

	// Sphere overlap to find nearby actors with gameplay tags
	TArray<AActor*> NearbyActors;
	TArray<TEnumAsByte<EObjectTypeQuery>> ObjectTypes;
	ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_WorldDynamic));
	ObjectTypes.Add(UEngineTypes::ConvertToObjectType(ECC_PhysicsBody));

	UKismetSystemLibrary::SphereOverlapActors(ActionWorld, Pawn->GetActorLocation(),
		ScanRadius, ObjectTypes, nullptr, TArray<AActor*>{Pawn}, NearbyActors);

	// Find best matching object via affordance rules
	const UUWAffordanceRule* BestRule = nullptr;
	float BestPriority = -1.0f;
	AActor* BestActor = nullptr;

	for (AActor* Candidate : NearbyActors)
	{
		IGameplayTagAssetInterface* TagInterface = Cast<IGameplayTagAssetInterface>(Candidate);
		if (!TagInterface) continue;

		FGameplayTagContainer ObjectTags;
		TagInterface->GetOwnedGameplayTags(ObjectTags);
		if (ObjectTags.IsEmpty()) continue;

		// Split object tags into affordances and properties for matching
		const UUWAffordanceRule* MatchedRule = AffordanceRules->FindBestMatch(NPCConditions, ObjectTags, ObjectTags);
		if (MatchedRule && MatchedRule->Priority > BestPriority)
		{
			BestPriority = MatchedRule->Priority;
			BestRule = MatchedRule;
			BestActor = Candidate;
		}
	}

	if (!BestActor)
	{
		// No usable object found — complete without action
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	ChosenObject = BestActor;
	bMovingToObject = true;
	ActionInstigator->MoveToActor(BestActor, 100.0f, true, true, true, nullptr, true);
}

void UUWRpaiTask_UseEnvironmentObject::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	if (!ActionInstigator) return;

	if (bMovingToObject)
	{
		if (ActionInstigator->GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			// Arrived at object — interact
			bMovingToObject = false;

			// Actual interaction (pick up, flip, throw) happens via GAS abilities
			// triggered by the affordance rule's ResultAction tag.
			// This task handles the AI decision + approach.
			CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		}
	}
}

void UUWRpaiTask_UseEnvironmentObject::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
	if (ActionInstigator)
	{
		ActionInstigator->StopMovement();
	}
	ChosenObject = nullptr;
	bMovingToObject = false;
}
