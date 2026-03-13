// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_StartMatch.h"
#include "Engine/World.h"
#include "UWFlowNodes.h"

// Forward-declared subsystem — include when available
// #include "Match/UWMatchFlowSubsystem.h"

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
		UE_LOG(LogUWFlowNodes, Warning, TEXT("StartMatch: UWMatchFlowSubsystem not found — subsystem may not be created yet"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	// Call TransitionTo(EUWMatchPhase::InProgress) via reflection
	UFunction* TransitionFunc = MatchSubsystem->FindFunction(FName("TransitionTo"));
	if (TransitionFunc)
	{
		// EUWMatchPhase::InProgress is expected to be value 1
		uint8 InProgressPhase = 1;
		MatchSubsystem->ProcessEvent(TransitionFunc, &InProgressPhase);
		TriggerOutput(TEXT("Started"), true);
	}
	else
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("StartMatch: TransitionTo function not found on subsystem"));
		TriggerOutput(TEXT("Failed"), true);
	}
}
