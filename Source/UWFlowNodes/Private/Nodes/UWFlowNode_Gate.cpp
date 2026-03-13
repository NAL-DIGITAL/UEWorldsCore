// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Gate.h"
#include "UWFlowNodes.h"

UUWFlowNode_Gate::UUWFlowNode_Gate(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Utility");
#endif
	InputPins = {
		FFlowPin(TEXT("Enter")),
		FFlowPin(TEXT("Open")),
		FFlowPin(TEXT("Close")),
		FFlowPin(TEXT("Toggle"))
	};
	OutputPins = { FFlowPin(TEXT("Out")) };

	bIsOpen = bStartOpen;
}

void UUWFlowNode_Gate::ExecuteInput(const FName& PinName)
{
	if (PinName == TEXT("Open"))
	{
		bIsOpen = true;
	}
	else if (PinName == TEXT("Close"))
	{
		bIsOpen = false;
	}
	else if (PinName == TEXT("Toggle"))
	{
		bIsOpen = !bIsOpen;
	}
	else if (PinName == TEXT("Enter"))
	{
		if (bIsOpen)
		{
			TriggerOutput(TEXT("Out"));
		}
	}
}

#if WITH_EDITOR
FString UUWFlowNode_Gate::GetNodeDescription() const
{
	return bStartOpen ? TEXT("Starts Open") : TEXT("Starts Closed");
}
#endif
