// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_EndMatch.h"
#include "Engine/World.h"
#include "Network/UWMatchFlowSubsystem.h"
#include "UWFlowNodes.h"

UUWFlowNode_EndMatch::UUWFlowNode_EndMatch(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Match");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = { FFlowPin(TEXT("Ended")) };
}

void UUWFlowNode_EndMatch::ExecuteInput(const FName& PinName)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("EndMatch: No world available"));
		TriggerOutput(TEXT("Ended"), true);
		return;
	}

	UUWMatchFlowSubsystem* MatchSubsystem = World->GetSubsystem<UUWMatchFlowSubsystem>();
	if (!MatchSubsystem)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("EndMatch: UWMatchFlowSubsystem not found"));
		TriggerOutput(TEXT("Ended"), true);
		return;
	}

	MatchSubsystem->TransitionTo(EUWMatchPhase::PostMatch);

	TriggerOutput(TEXT("Ended"), true);
}
