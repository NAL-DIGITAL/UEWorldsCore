// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_StartMatch.h"
#include "Engine/World.h"
#include "Network/UWMatchFlowSubsystem.h"
#include "UWFlowNodes.h"

UUWFlowNode_StartMatch::UUWFlowNode_StartMatch(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Match");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Started")),
		FFlowPin(TEXT("Failed"))
	};
}

void UUWFlowNode_StartMatch::ExecuteInput(const FName& PinName)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("StartMatch: No world available"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	UUWMatchFlowSubsystem* MatchSubsystem = World->GetSubsystem<UUWMatchFlowSubsystem>();
	if (!MatchSubsystem)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("StartMatch: UWMatchFlowSubsystem not found"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	if (MatchSubsystem->TransitionTo(EUWMatchPhase::InProgress))
	{
		TriggerOutput(TEXT("Started"), true);
	}
	else
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("StartMatch: Failed to transition to InProgress"));
		TriggerOutput(TEXT("Failed"), true);
	}
}
