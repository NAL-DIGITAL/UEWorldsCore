// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Counter.h"
#include "UWFlowNodes.h"

UUWFlowNode_Counter::UUWFlowNode_Counter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Utility");
#endif
	InputPins = {
		FFlowPin(TEXT("In")),
		FFlowPin(TEXT("Reset"))
	};
	OutputPins = { FFlowPin(TEXT("Reached")) };
}

void UUWFlowNode_Counter::ExecuteInput(const FName& PinName)
{
	if (PinName == TEXT("Reset"))
	{
		CurrentCount = 0;
		return;
	}

	// Default "In" pin
	CurrentCount++;

	if (CurrentCount >= Threshold)
	{
		TriggerOutput(TEXT("Reached"));
	}
}

#if WITH_EDITOR
FString UUWFlowNode_Counter::GetNodeDescription() const
{
	return FString::Printf(TEXT("Threshold: %d"), Threshold);
}
#endif
