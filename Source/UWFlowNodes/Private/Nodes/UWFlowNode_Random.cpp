// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Random.h"
#include "UWFlowNodes.h"

UUWFlowNode_Random::UUWFlowNode_Random(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Utility");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Out_0")),
		FFlowPin(TEXT("Out_1")),
		FFlowPin(TEXT("Out_2")),
		FFlowPin(TEXT("Out_3"))
	};
}

void UUWFlowNode_Random::ExecuteInput(const FName& PinName)
{
	const int32 ClampedOutputs = FMath::Clamp(NumOutputs, 1, 4);
	const int32 Index = FMath::RandRange(0, ClampedOutputs - 1);
	const FString PinNameStr = FString::Printf(TEXT("Out_%d"), Index);

	TriggerOutput(*PinNameStr, true);
}

#if WITH_EDITOR
FString UUWFlowNode_Random::GetNodeDescription() const
{
	return FString::Printf(TEXT("%d outputs"), FMath::Clamp(NumOutputs, 1, 4));
}
#endif
