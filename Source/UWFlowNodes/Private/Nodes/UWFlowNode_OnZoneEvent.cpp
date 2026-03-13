// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_OnZoneEvent.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWZone.h"
#include "UWFlowNodes.h"

UUWFlowNode_OnZoneEvent::UUWFlowNode_OnZoneEvent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Zone");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Entered")),
		FFlowPin(TEXT("Exited"))
	};
}

void UUWFlowNode_OnZoneEvent::ExecuteInput(const FName& PinName)
{
	if (ZoneID.IsNone())
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("OnZoneEvent: No ZoneID set"));
		return;
	}

	UUWSubsystem* Subsystem = UUWSubsystem::Get(this);
	if (!Subsystem)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("OnZoneEvent: Could not find UWSubsystem"));
		return;
	}

	AUWPrimitive* Primitive = Subsystem->FindPrimitiveByID(ZoneID);
	AUWZone* Zone = Cast<AUWZone>(Primitive);
	if (!Zone)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("OnZoneEvent: Zone '%s' not found or not a UWZone"), *ZoneID.ToString());
		return;
	}

	BoundZone = Zone;
	Zone->OnActorEntered.AddDynamic(this, &UUWFlowNode_OnZoneEvent::OnActorEntered);
	Zone->OnActorExited.AddDynamic(this, &UUWFlowNode_OnZoneEvent::OnActorExited);
}

void UUWFlowNode_OnZoneEvent::OnActorEntered(AUWZone* Zone, AActor* Actor)
{
	TriggerOutput(TEXT("Entered"));
}

void UUWFlowNode_OnZoneEvent::OnActorExited(AUWZone* Zone, AActor* Actor)
{
	TriggerOutput(TEXT("Exited"));
}

void UUWFlowNode_OnZoneEvent::Cleanup()
{
	if (AUWZone* Zone = BoundZone.Get())
	{
		Zone->OnActorEntered.RemoveDynamic(this, &UUWFlowNode_OnZoneEvent::OnActorEntered);
		Zone->OnActorExited.RemoveDynamic(this, &UUWFlowNode_OnZoneEvent::OnActorExited);
	}
	BoundZone.Reset();
}

#if WITH_EDITOR
FString UUWFlowNode_OnZoneEvent::GetNodeDescription() const
{
	return ZoneID.IsNone() ? TEXT("No zone") : ZoneID.ToString();
}
#endif
