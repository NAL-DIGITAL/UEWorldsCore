// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/Actions/UWRpaiTask_FormGroup.h"
#include "AI/UWNPCGroupSubsystem.h"
#include "AI/UWNPCCharacter.h"
#include "AI/UWAINPCData.h"
#include "AI/UWNPCTags.h"
#include "AI/UWAISignalSubsystem.h"
#include "AI/UWRpaiStateAdapter.h"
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

	APawn* Pawn = ActionInstigator->GetPawn();
	if (!Pawn)
	{
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	// Get NPC handle from the pawn
	AUWNPCCharacter* NPCCharacter = Cast<AUWNPCCharacter>(Pawn);
	if (!NPCCharacter || !NPCCharacter->NPCHandle.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWRpaiTask_FormGroup: Pawn '%s' is not an AUWNPCCharacter or has no valid NPCHandle"),
			*Pawn->GetName());
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	UUWNPCGroupSubsystem* GroupSubsystem = ActionWorld->GetSubsystem<UUWNPCGroupSubsystem>();
	if (!GroupSubsystem)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWRpaiTask_FormGroup: UWNPCGroupSubsystem not available"));
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	const FUWNPCHandle& MyHandle = NPCCharacter->NPCHandle;

	// Check if we're already in a group
	FUWGroupHandle ExistingGroup = GroupSubsystem->GetNPCGroup(MyHandle);
	if (ExistingGroup.IsValid())
	{
		// Already in a group — task is satisfied
		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
		return;
	}

	// Collect group tags from the NPC's data asset for group compatibility matching
	FGameplayTagContainer GroupTags;
	if (NPCCharacter->NPCData)
	{
		GroupTags = NPCCharacter->NPCData->OwnedTags;
	}

	FVector MyLocation = Pawn->GetActorLocation();

	// Search for nearby compatible groups to join
	TArray<FUWGroupHandle> NearbyGroups = GroupSubsystem->FindGroupsNearby(MyLocation, SearchRadius, GroupTags);

	for (const FUWGroupHandle& GroupHandle : NearbyGroups)
	{
		// Try to join the first compatible group
		if (GroupSubsystem->JoinGroup(MyHandle, GroupHandle))
		{
			UE_LOG(LogTemp, Log, TEXT("UWRpaiTask_FormGroup: NPC %d joined existing group %d"),
				MyHandle.UniqueID, GroupHandle.GroupID);
			CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
			return;
		}
	}

	// No existing groups found — create a new one with this NPC as leader
	FUWGroupHandle NewGroup = GroupSubsystem->CreateGroup(
		MyHandle,
		EUWGroupStrategy::Leader,
		GroupTags,
		EUWFormationType::Wedge
	);

	if (NewGroup.IsValid())
	{
		UE_LOG(LogTemp, Log, TEXT("UWRpaiTask_FormGroup: NPC %d created new group %d as leader"),
			MyHandle.UniqueID, NewGroup.GroupID);

		// Broadcast FormUp signal to attract nearby allies to this group
		if (UUWAISignalSubsystem* SignalBus = ActionWorld->GetSubsystem<UUWAISignalSubsystem>())
		{
			FUWAISignal Signal;
			Signal.Sender = MyHandle;
			Signal.SignalType = UWTags::AI_Signal_FormUp;
			Signal.Location = MyLocation;
			Signal.Radius = SearchRadius;
			Signal.Intensity = 1.0f;
			Signal.RelatedActor = Pawn;
			SignalBus->BroadcastSignal(Signal);
		}

		CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("UWRpaiTask_FormGroup: NPC %d failed to create a new group"),
			MyHandle.UniqueID);
		CancelActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
	}
}

void UUWRpaiTask_FormGroup::ReceiveUpdateActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	float DeltaSeconds, FRpaiMemoryStruct ActionMemory,
	AActor* ActionTargetActor, UWorld* ActionWorld)
{
	// This task completes in Start — if we reach Update, just complete
	CompleteActionTask(ActionInstigator, CurrentState, ActionMemory, ActionTargetActor, ActionWorld);
}

void UUWRpaiTask_FormGroup::ReceiveCancelActionTask_Implementation(
	AAIController* ActionInstigator, URpaiState* CurrentState,
	FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld,
	bool bCancelShouldExitPlan)
{
}
