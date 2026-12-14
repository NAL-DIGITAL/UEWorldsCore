// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_ExecutePCG.h"
#include "PCGComponent.h"

UUWFlowNode_ExecutePCG::UUWFlowNode_ExecutePCG()
{
#if WITH_EDITOR
	Category = TEXT("Procedural");
	NodeDisplayStyle = FlowNodeStyle::Custom;
#endif

	InputPins = {
		FFlowPin(TEXT("Generate")),
		FFlowPin(TEXT("Cleanup"))
	};

	OutputPins = {
		FFlowPin(TEXT("OnGenerated")),
		FFlowPin(TEXT("OnCleaned"))
	};
}

void UUWFlowNode_ExecutePCG::ExecuteInput(const FName& PinName)
{
	AActor* Actor = TargetActor.Get();
	if (!Actor)
	{
		LogError(TEXT("No target actor set or actor not loaded"));
		return;
	}

	UPCGComponent* PCGComp = Actor->FindComponentByClass<UPCGComponent>();
	if (!PCGComp)
	{
		LogError(FString::Printf(TEXT("Actor '%s' has no PCGComponent"), *Actor->GetName()));
		return;
	}

	CachedPCGComponent = PCGComp;

	if (PinName == TEXT("Generate"))
	{
		// Bind completion delegate
		if (!GeneratedDelegateHandle.IsValid())
		{
			GeneratedDelegateHandle = PCGComp->OnPCGGraphGeneratedDelegate.AddUObject(
				this, &UUWFlowNode_ExecutePCG::OnPCGGenerationComplete);
		}

		PCGComp->GenerateLocal(/*bForce=*/ bForceRegenerate);
	}
	else if (PinName == TEXT("Cleanup"))
	{
		PCGComp->CleanupLocal(bRemoveComponentsOnCleanup);
		TriggerOutput(TEXT("OnCleaned"));
	}
}

void UUWFlowNode_ExecutePCG::OnPCGGenerationComplete(UPCGComponent* Component)
{
	if (Component == CachedPCGComponent.Get())
	{
		TriggerOutput(TEXT("OnGenerated"));
	}
}

void UUWFlowNode_ExecutePCG::Cleanup()
{
	if (UPCGComponent* PCGComp = CachedPCGComponent.Get())
	{
		if (GeneratedDelegateHandle.IsValid())
		{
			PCGComp->OnPCGGraphGeneratedDelegate.Remove(GeneratedDelegateHandle);
			GeneratedDelegateHandle.Reset();
		}
	}

	CachedPCGComponent.Reset();

	Super::Cleanup();
}

#if WITH_EDITOR
FString UUWFlowNode_ExecutePCG::GetNodeDescription() const
{
	if (AActor* Actor = TargetActor.Get())
	{
		return FString::Printf(TEXT("PCG: %s"), *Actor->GetName());
	}
	return TEXT("Execute PCG (no target)");
}
#endif
