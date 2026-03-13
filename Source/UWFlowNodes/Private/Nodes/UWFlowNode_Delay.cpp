// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Delay.h"
#include "UWFlowNodes.h"

UUWFlowNode_Delay::UUWFlowNode_Delay(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Utility");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = { FFlowPin(TEXT("Out")) };
}

void UUWFlowNode_Delay::ExecuteInput(const FName& PinName)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("Delay: No world available"));
		return;
	}

	World->GetTimerManager().SetTimer(
		DelayTimerHandle,
		this,
		&UUWFlowNode_Delay::OnDelayFinished,
		DelaySeconds,
		false
	);
}

void UUWFlowNode_Delay::OnDelayFinished()
{
	TriggerOutput(TEXT("Out"), true);
}

void UUWFlowNode_Delay::Cleanup()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(DelayTimerHandle);
	}
}

#if WITH_EDITOR
FString UUWFlowNode_Delay::GetNodeDescription() const
{
	return FString::Printf(TEXT("%.2fs"), DelaySeconds);
}
#endif
