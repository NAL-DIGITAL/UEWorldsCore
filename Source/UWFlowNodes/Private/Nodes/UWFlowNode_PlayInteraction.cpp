// Copyright NALWorlds Team. All Rights Reserved.

#include "Nodes/UWFlowNode_PlayInteraction.h"
#include "Animation/UWInteractionAnimComponent.h"
#include "UWFlowNodes.h"

UUWFlowNode_PlayInteraction::UUWFlowNode_PlayInteraction()
	: Super()
{
#if WITH_EDITOR
	Category = TEXT("UW Animation");
#endif
	InputPins = {
		FFlowPin(TEXT("Play")),
		FFlowPin(TEXT("Stop"))
	};
	OutputPins = {
		FFlowPin(TEXT("Started")),
		FFlowPin(TEXT("Ended")),
		FFlowPin(TEXT("Failed"))
	};
}

void UUWFlowNode_PlayInteraction::ExecuteInput(const FName& PinName)
{
	UUWInteractionAnimComponent* InteractionComp = FindInteractionComponent();
	if (!InteractionComp)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("PlayInteraction: No UUWInteractionAnimComponent found on context actor"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	if (PinName == TEXT("Stop"))
	{
		InteractionComp->StopInteraction();
		// OnInteractionEnded delegate will fire "Ended" if an interaction was active.
		// If nothing was playing, just pass through silently.
		return;
	}

	// "Play" pin — attempt to play interaction on the flow owner (target)
	// Bind to OnInteractionEnded before playing so we don't miss the callback
	if (!BoundComponent.IsValid() || BoundComponent.Get() != InteractionComp)
	{
		// Unbind from previous component if any
		if (UUWInteractionAnimComponent* OldComp = BoundComponent.Get())
		{
			OldComp->OnInteractionEnded.RemoveDynamic(this, &UUWFlowNode_PlayInteraction::HandleInteractionEnded);
		}

		InteractionComp->OnInteractionEnded.AddDynamic(this, &UUWFlowNode_PlayInteraction::HandleInteractionEnded);
		BoundComponent = InteractionComp;
	}

	// The target for TryPlayInteraction is the flow owner actor.
	// The component lives on the character (interactor), and the flow owner
	// is the object being interacted with.
	AActor* TargetActor = TryGetRootFlowActorOwner();
	if (!TargetActor)
	{
		UE_LOG(LogUWFlowNodes, Warning, TEXT("PlayInteraction: No flow owner actor to use as interaction target"));
		TriggerOutput(TEXT("Failed"), true);
		return;
	}

	const bool bStarted = InteractionComp->TryPlayInteraction(TargetActor);
	if (bStarted)
	{
		TriggerOutput(TEXT("Started"));
		// "Ended" will fire asynchronously via HandleInteractionEnded
	}
	else
	{
		UE_LOG(LogUWFlowNodes, Verbose, TEXT("PlayInteraction: TryPlayInteraction returned false for target %s"),
			*TargetActor->GetName());
		TriggerOutput(TEXT("Failed"), true);
	}
}

void UUWFlowNode_PlayInteraction::HandleInteractionEnded(AActor* TargetActor, FGameplayTag AffordanceTag)
{
	TriggerOutput(TEXT("Ended"));
}

void UUWFlowNode_PlayInteraction::Cleanup()
{
	if (UUWInteractionAnimComponent* Comp = BoundComponent.Get())
	{
		Comp->OnInteractionEnded.RemoveDynamic(this, &UUWFlowNode_PlayInteraction::HandleInteractionEnded);
	}
	BoundComponent.Reset();
}

UUWInteractionAnimComponent* UUWFlowNode_PlayInteraction::FindInteractionComponent() const
{
	// Try flow owner first
	if (AActor* Owner = TryGetRootFlowActorOwner())
	{
		if (UUWInteractionAnimComponent* Comp = Owner->FindComponentByClass<UUWInteractionAnimComponent>())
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
				return Pawn->FindComponentByClass<UUWInteractionAnimComponent>();
			}
		}
	}

	return nullptr;
}

#if WITH_EDITOR
FString UUWFlowNode_PlayInteraction::GetNodeDescription() const
{
	if (TargetAffordanceTag.IsValid())
	{
		return TargetAffordanceTag.ToString();
	}
	return TEXT("Auto-detect affordance");
}
#endif
