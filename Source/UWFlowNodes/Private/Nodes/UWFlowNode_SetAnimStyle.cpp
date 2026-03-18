// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_SetAnimStyle.h"
#include "Animation/UWAnimationStyleComponent.h"
#include "UWFlowNodes.h"

UUWFlowNode_SetAnimStyle::UUWFlowNode_SetAnimStyle()
	: Super()
{
#if WITH_EDITOR
	Category = TEXT("UW Animation");
#endif
	InputPins = {
		FFlowPin(TEXT("In")),
		FFlowPin(TEXT("Clear"))
	};
	OutputPins = {
		FFlowPin(TEXT("Out")),
		FFlowPin(TEXT("Changed"))
	};
}

void UUWFlowNode_SetAnimStyle::ExecuteInput(const FName& PinName)
{
	UUWAnimationStyleComponent* StyleComp = FindStyleComponent();
	if (!StyleComp)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("SetAnimStyle: No UUWAnimationStyleComponent found on context actor"));
		TriggerOutput(TEXT("Out"), true);
		return;
	}

	if (PinName == TEXT("Clear") || !bUseOverride)
	{
		const FGameplayTag OldTag = StyleComp->TargetStyle.ActiveStyleTag;
		StyleComp->ClearStyleOverride();
		const FGameplayTag NewTag = StyleComp->TargetStyle.ActiveStyleTag;

		if (OldTag != NewTag)
		{
			TriggerOutput(TEXT("Changed"));
		}
		TriggerOutput(TEXT("Out"), true);
	}
	else
	{
		// "In" pin — apply override
		const FGameplayTag OldTag = StyleComp->TargetStyle.ActiveStyleTag;
		StyleComp->SetStyleOverride(StyleOverride);
		const FGameplayTag NewTag = StyleComp->TargetStyle.ActiveStyleTag;

		if (OldTag != NewTag)
		{
			TriggerOutput(TEXT("Changed"));
		}
		TriggerOutput(TEXT("Out"), true);
	}
}

UUWAnimationStyleComponent* UUWFlowNode_SetAnimStyle::FindStyleComponent() const
{
	// Try flow owner first
	if (AActor* Owner = TryGetRootFlowActorOwner())
	{
		if (UUWAnimationStyleComponent* Comp = Owner->FindComponentByClass<UUWAnimationStyleComponent>())
		{
			return Comp;
		}
	}

	// Try player pawn
	if (UWorld* World = GetWorld())
	{
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			if (APawn* Pawn = PC->GetPawn())
			{
				return Pawn->FindComponentByClass<UUWAnimationStyleComponent>();
			}
		}
	}

	return nullptr;
}

#if WITH_EDITOR
FString UUWFlowNode_SetAnimStyle::GetNodeDescription() const
{
	if (!bUseOverride)
	{
		return TEXT("Clear Override");
	}
	if (StyleOverride.ActiveStyleTag.IsValid())
	{
		return FString::Printf(TEXT("Style: %s\nE:%.1f O:%.1f T:%.1f I:%.1f W:%.1f"),
			*StyleOverride.ActiveStyleTag.ToString(),
			StyleOverride.Energy,
			StyleOverride.Openness,
			StyleOverride.Tension,
			StyleOverride.Irregularity,
			StyleOverride.Weight);
	}
	return FString::Printf(TEXT("E:%.1f O:%.1f T:%.1f I:%.1f W:%.1f"),
		StyleOverride.Energy,
		StyleOverride.Openness,
		StyleOverride.Tension,
		StyleOverride.Irregularity,
		StyleOverride.Weight);
}
#endif
