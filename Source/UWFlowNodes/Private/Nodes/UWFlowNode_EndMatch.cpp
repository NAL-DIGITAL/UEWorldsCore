// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_EndMatch.h"
#include "Engine/World.h"
#include "UWFlowNodes.h"

// Forward-declared subsystem — include when available
// #include "Match/UWMatchFlowSubsystem.h"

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

	// UUWMatchFlowSubsystem is being created in parallel — resolve at runtime
	UWorldSubsystem* MatchSubsystem = nullptr;
	for (auto It = World->GetSubsystemArray<UWorldSubsystem>().CreateConstIterator(); It; ++It)
	{
		if ((*It)->GetClass()->GetName().Contains(TEXT("UWMatchFlowSubsystem")))
		{
			MatchSubsystem = *It;
			break;
		}
	}

	if (!MatchSubsystem)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("EndMatch: UWMatchFlowSubsystem not found — subsystem may not be created yet"));
		TriggerOutput(TEXT("Ended"), true);
		return;
	}

	// Call TransitionTo(EUWMatchPhase::PostMatch) via reflection
	UFunction* TransitionFunc = MatchSubsystem->FindFunction(FName("TransitionTo"));
	if (TransitionFunc)
	{
		// EUWMatchPhase::PostMatch is expected to be value 2
		uint8 PostMatchPhase = 2;
		MatchSubsystem->ProcessEvent(TransitionFunc, &PostMatchPhase);
	}
	else
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("EndMatch: TransitionTo function not found on subsystem"));
	}

	TriggerOutput(TEXT("Ended"), true);
}
