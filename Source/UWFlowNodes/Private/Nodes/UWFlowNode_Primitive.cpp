// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_Primitive.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "UWFlowNodes.h"

// ========== Base ==========

UUWFlowNode_PrimitiveBase::UUWFlowNode_PrimitiveBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Primitive");
#endif
}

TArray<AUWPrimitive*> UUWFlowNode_PrimitiveBase::FindTargetPrimitives() const
{
	TArray<AUWPrimitive*> Result;

	UUWSubsystem* Subsystem = UUWSubsystem::Get(this);
	if (!Subsystem)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("UWFlowNode: Could not find UWSubsystem"));
		return Result;
	}

	// Find by ID first
	if (!PrimitiveID.IsNone())
	{
		if (AUWPrimitive* Primitive = Subsystem->FindPrimitiveByID(PrimitiveID))
		{
			Result.Add(Primitive);
		}
	}
	// Otherwise find by tags
	else if (PrimitiveTags.Num() > 0)
	{
		for (const FGameplayTag& Tag : PrimitiveTags)
		{
			Result.Append(Subsystem->FindPrimitivesWithTag(Tag));
		}
	}

	return Result;
}

AUWPrimitive* UUWFlowNode_PrimitiveBase::FindPrimitiveByID() const
{
	if (PrimitiveID.IsNone())
	{
		return nullptr;
	}

	if (UUWSubsystem* Subsystem = UUWSubsystem::Get(this))
	{
		return Subsystem->FindPrimitiveByID(PrimitiveID);
	}

	return nullptr;
}

#if WITH_EDITOR
FString UUWFlowNode_PrimitiveBase::GetNodeDescription() const
{
	if (!PrimitiveID.IsNone())
	{
		return PrimitiveID.ToString();
	}
	if (PrimitiveTags.Num() > 0)
	{
		return PrimitiveTags.ToStringSimple();
	}
	return TEXT("No target");
}
#endif

// ========== Activate ==========

UUWFlowNode_ActivatePrimitive::UUWFlowNode_ActivatePrimitive(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NotFound"))
	};
}

void UUWFlowNode_ActivatePrimitive::ExecuteInput(const FName& PinName)
{
	TArray<AUWPrimitive*> Primitives = FindTargetPrimitives();

	if (Primitives.Num() == 0)
	{
		TriggerOutput(TEXT("NotFound"), true);
		return;
	}

	for (AUWPrimitive* Primitive : Primitives)
	{
		if (Primitive)
		{
			Primitive->Activate();
		}
	}

	TriggerOutput(TEXT("Success"), true);
}

// ========== Deactivate ==========

UUWFlowNode_DeactivatePrimitive::UUWFlowNode_DeactivatePrimitive(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NotFound"))
	};
}

void UUWFlowNode_DeactivatePrimitive::ExecuteInput(const FName& PinName)
{
	TArray<AUWPrimitive*> Primitives = FindTargetPrimitives();

	if (Primitives.Num() == 0)
	{
		TriggerOutput(TEXT("NotFound"), true);
		return;
	}

	for (AUWPrimitive* Primitive : Primitives)
	{
		if (Primitive)
		{
			Primitive->Deactivate();
		}
	}

	TriggerOutput(TEXT("Success"), true);
}

// ========== Reset ==========

UUWFlowNode_ResetPrimitive::UUWFlowNode_ResetPrimitive(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NotFound"))
	};
}

void UUWFlowNode_ResetPrimitive::ExecuteInput(const FName& PinName)
{
	TArray<AUWPrimitive*> Primitives = FindTargetPrimitives();

	if (Primitives.Num() == 0)
	{
		TriggerOutput(TEXT("NotFound"), true);
		return;
	}

	for (AUWPrimitive* Primitive : Primitives)
	{
		if (Primitive)
		{
			Primitive->Reset();
		}
	}

	TriggerOutput(TEXT("Success"), true);
}

// ========== Disable ==========

UUWFlowNode_DisablePrimitive::UUWFlowNode_DisablePrimitive(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NotFound"))
	};
}

void UUWFlowNode_DisablePrimitive::ExecuteInput(const FName& PinName)
{
	TArray<AUWPrimitive*> Primitives = FindTargetPrimitives();

	if (Primitives.Num() == 0)
	{
		TriggerOutput(TEXT("NotFound"), true);
		return;
	}

	for (AUWPrimitive* Primitive : Primitives)
	{
		if (Primitive)
		{
			Primitive->Disable();
		}
	}

	TriggerOutput(TEXT("Success"), true);
}

// ========== Send Signal ==========

UUWFlowNode_SendSignal::UUWFlowNode_SendSignal(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Success")),
		FFlowPin(TEXT("NotFound"))
	};
}

void UUWFlowNode_SendSignal::ExecuteInput(const FName& PinName)
{
	if (SignalName.IsNone())
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("SendSignal: No signal name specified"));
		TriggerOutput(TEXT("NotFound"), true);
		return;
	}

	TArray<AUWPrimitive*> Primitives = FindTargetPrimitives();

	if (Primitives.Num() == 0)
	{
		TriggerOutput(TEXT("NotFound"), true);
		return;
	}

	FUWSignalPayload Payload;
	for (AUWPrimitive* Primitive : Primitives)
	{
		if (Primitive)
		{
			Primitive->SendSignal(SignalName, Payload);
		}
	}

	TriggerOutput(TEXT("Success"), true);
}

#if WITH_EDITOR
FString UUWFlowNode_SendSignal::GetNodeDescription() const
{
	FString BaseDesc = Super::GetNodeDescription();
	return FString::Printf(TEXT("%s\nSignal: %s"), *BaseDesc, *SignalName.ToString());
}
#endif

// ========== Check State ==========

UUWFlowNode_CheckPrimitiveState::UUWFlowNode_CheckPrimitiveState(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Active")),
		FFlowPin(TEXT("Inactive")),
		FFlowPin(TEXT("Disabled")),
		FFlowPin(TEXT("NotFound"))
	};
}

void UUWFlowNode_CheckPrimitiveState::ExecuteInput(const FName& PinName)
{
	AUWPrimitive* Primitive = FindPrimitiveByID();

	if (!Primitive)
	{
		// Try tags
		TArray<AUWPrimitive*> Primitives = FindTargetPrimitives();
		if (Primitives.Num() > 0)
		{
			Primitive = Primitives[0];
		}
	}

	if (!Primitive)
	{
		TriggerOutput(TEXT("NotFound"), true);
		return;
	}

	switch (Primitive->CurrentState)
	{
	case EUWPrimitiveState::Active:
		TriggerOutput(TEXT("Active"), true);
		break;
	case EUWPrimitiveState::Inactive:
		TriggerOutput(TEXT("Inactive"), true);
		break;
	case EUWPrimitiveState::Disabled:
		TriggerOutput(TEXT("Disabled"), true);
		break;
	default:
		TriggerOutput(TEXT("NotFound"), true);
		break;
	}
}

#if WITH_EDITOR
FString UUWFlowNode_CheckPrimitiveState::GetNodeDescription() const
{
	return Super::GetNodeDescription();
}
#endif
