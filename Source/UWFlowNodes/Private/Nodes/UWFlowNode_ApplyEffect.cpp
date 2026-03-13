// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_ApplyEffect.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "UWFlowNodes.h"

UUWFlowNode_ApplyEffect::UUWFlowNode_ApplyEffect(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
#if WITH_EDITOR
	Category = TEXT("UW Zone");
#endif
	InputPins = { UFlowNode::DefaultInputPin };
	OutputPins = {
		FFlowPin(TEXT("Applied")),
		FFlowPin(TEXT("Failed"))
	};
}

void UUWFlowNode_ApplyEffect::ExecuteInput(const FName& PinName)
{
	if (!EffectClass)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("ApplyEffect: No EffectClass set"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	if (TargetPrimitiveID.IsNone())
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("ApplyEffect: No TargetPrimitiveID set"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	UUWSubsystem* Subsystem = UUWSubsystem::Get(this);
	if (!Subsystem)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("ApplyEffect: Could not find UWSubsystem"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	AUWPrimitive* Primitive = Subsystem->FindPrimitiveByID(TargetPrimitiveID);
	if (!Primitive)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("ApplyEffect: Primitive '%s' not found"), *TargetPrimitiveID.ToString());
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	// Get AbilitySystemComponent from target
	UAbilitySystemComponent* ASC = nullptr;
	if (IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Primitive))
	{
		ASC = ASI->GetAbilitySystemComponent();
	}

	if (!ASC)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("ApplyEffect: Target '%s' has no AbilitySystemComponent"), *TargetPrimitiveID.ToString());
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	FGameplayEffectContextHandle Context = ASC->MakeEffectContext();
	FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(EffectClass, 1.0f, Context);

	if (Spec.IsValid())
	{
		ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
		TriggerOutput(TEXT("Applied"), true);
	}
	else
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("ApplyEffect: Failed to create effect spec"));
		TriggerOutput(TEXT("Failed"), true);
	}
}

#if WITH_EDITOR
FString UUWFlowNode_ApplyEffect::GetNodeDescription() const
{
	FString EffectName = EffectClass ? EffectClass->GetName() : TEXT("None");
	return FString::Printf(TEXT("%s -> %s"), *EffectName, *TargetPrimitiveID.ToString());
}
#endif
