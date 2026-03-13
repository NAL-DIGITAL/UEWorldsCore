// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_PlayCinematic.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "UWFlowNodes.h"

// AUWCinematicTrigger forward-declared in header; we operate via UWPrimitive signals
// since the class may not be available yet.

UUWFlowNode_PlayCinematic::UUWFlowNode_PlayCinematic(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW World");
#endif
	InputPins = {
		FFlowPin(TEXT("In")),
		FFlowPin(TEXT("Stop"))
	};
	OutputPins = { FFlowPin(TEXT("Finished")) };
}

void UUWFlowNode_PlayCinematic::ExecuteInput(const FName& PinName)
{
	if (CinematicTriggerID.IsNone())
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("PlayCinematic: No CinematicTriggerID set"));
		TriggerOutput(TEXT("Finished"), true);
		return;
	}

	UUWSubsystem* Subsystem = UUWSubsystem::Get(this);
	if (!Subsystem)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("PlayCinematic: Could not find UWSubsystem"));
		TriggerOutput(TEXT("Finished"), true);
		return;
	}

	AUWPrimitive* Primitive = Subsystem->FindPrimitiveByID(CinematicTriggerID);
	if (!Primitive)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("PlayCinematic: Primitive '%s' not found"), *CinematicTriggerID.ToString());
		TriggerOutput(TEXT("Finished"), true);
		return;
	}

	FUWSignalPayload Payload;

	if (PinName == TEXT("Stop"))
	{
		Primitive->SendSignal(FName("StopCinematic"), Payload);
	}
	else
	{
		// "In" pin — play
		Primitive->SendSignal(FName("PlayCinematic"), Payload);
	}

	TriggerOutput(TEXT("Finished"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_PlayCinematic::GetNodeDescription() const
{
	return CinematicTriggerID.IsNone() ? TEXT("No trigger") : CinematicTriggerID.ToString();
}
#endif
