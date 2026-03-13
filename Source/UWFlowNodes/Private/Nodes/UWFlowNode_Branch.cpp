// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Branch.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "UWFlowNodes.h"

UUWFlowNode_Branch::UUWFlowNode_Branch(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Utility");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("True")),
		FFlowPin(TEXT("False"))
	};
}

void UUWFlowNode_Branch::ExecuteInput(const FName& PinName)
{
	if (!ConditionTag.IsValid())
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("Branch: No condition tag set"));
		TriggerOutput(TEXT("False"), true);
		return;
	}

	UUWSubsystem* Subsystem = UUWSubsystem::Get(this);
	if (!Subsystem)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("Branch: Could not find UWSubsystem"));
		TriggerOutput(TEXT("False"), true);
		return;
	}

	AUWPrimitive* Primitive = Subsystem->FindPrimitiveByID(TargetPrimitiveID);
	if (!Primitive)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("Branch: Primitive '%s' not found"), *TargetPrimitiveID.ToString());
		TriggerOutput(TEXT("False"), true);
		return;
	}

	FGameplayTagContainer OwnedTags;
	Primitive->GetOwnedGameplayTags(OwnedTags);

	if (OwnedTags.HasTag(ConditionTag))
	{
		TriggerOutput(TEXT("True"), true);
	}
	else
	{
		TriggerOutput(TEXT("False"), true);
	}
}

#if WITH_EDITOR
FString UUWFlowNode_Branch::GetNodeDescription() const
{
	return FString::Printf(TEXT("%s has %s?"), *TargetPrimitiveID.ToString(), *ConditionTag.ToString());
}
#endif
