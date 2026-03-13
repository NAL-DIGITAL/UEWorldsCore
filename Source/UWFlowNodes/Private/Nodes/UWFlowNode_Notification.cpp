// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Notification.h"
#include "Core/UWHUDSubsystem.h"
#include "Engine/World.h"
#include "UWFlowNodes.h"

UUWFlowNode_Notification::UUWFlowNode_Notification(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW World");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = { FFlowPin(TEXT("Out")) };
}

void UUWFlowNode_Notification::ExecuteInput(const FName& PinName)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("Notification: No world available"));
		TriggerOutput(TEXT("Out"), true);
		return;
	}

	UUWHUDSubsystem* HUD = World->GetSubsystem<UUWHUDSubsystem>();
	if (!HUD)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("Notification: UWHUDSubsystem not found"));
		TriggerOutput(TEXT("Out"), true);
		return;
	}

	HUD->ShowNotification(Message, Duration);
	TriggerOutput(TEXT("Out"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_Notification::GetNodeDescription() const
{
	return Message.IsEmpty() ? TEXT("No message") : Message.ToString();
}
#endif
