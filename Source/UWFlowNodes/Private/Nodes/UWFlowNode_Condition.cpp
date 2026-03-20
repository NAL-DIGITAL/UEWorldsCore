// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Condition.h"
#include "UWFlowNodes.h"

UUWFlowNode_Condition::UUWFlowNode_Condition()
	: Super()
{
#if WITH_EDITOR
	Category = TEXT("UW Logic");
#endif
	InputPins = { FFlowPin(TEXT("In")) };
	OutputPins = {
		FFlowPin(TEXT("True")),
		FFlowPin(TEXT("False"))
	};
}

void UUWFlowNode_Condition::ExecuteInput(const FName& PinName)
{
	// Resolve context actor: use the identity actor if available, otherwise null
	AActor* ContextActor = TryGetRootFlowActorOwner();

	if (Condition && Condition->Evaluate(ContextActor))
	{
		TriggerOutput(TEXT("True"));
	}
	else
	{
		TriggerOutput(TEXT("False"));
	}
}

#if WITH_EDITOR
FString UUWFlowNode_Condition::GetNodeDescription() const
{
	return Condition ? Condition->GetDescription() : TEXT("No condition set");
}
#endif
