// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "GameplayTagContainer.h"
#include "UWFlowNode_PlayInteraction.generated.h"

class UUWInteractionAnimComponent;

/**
 * Play or stop an affordance-based interaction animation on the context actor.
 *
 * "Play" pin: find UUWInteractionAnimComponent, call TryPlayInteraction() on
 *             the flow owner actor (target). Fires "Started" or "Failed".
 * "Stop" pin: call StopInteraction() to interrupt any running interaction.
 *
 * Binds to OnInteractionEnded to fire the "Ended" output when the montage
 * finishes or is interrupted.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Play Interaction"))
class UWFLOWNODES_API UUWFlowNode_PlayInteraction : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_PlayInteraction();

	/**
	 * Specific affordance tag to trigger (optional).
	 * If empty, the component auto-detects from the target actor's tags.
	 */
	UPROPERTY(EditAnywhere, Category = "UW Animation")
	FGameplayTag TargetAffordanceTag;

protected:
	virtual void ExecuteInput(const FName& PinName) override;
	virtual void Cleanup() override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif

private:
	/** Find UUWInteractionAnimComponent on the flow owner or player pawn */
	UUWInteractionAnimComponent* FindInteractionComponent() const;

	/** Callback bound to UUWInteractionAnimComponent::OnInteractionEnded */
	UFUNCTION()
	void HandleInteractionEnded(AActor* TargetActor, FGameplayTag AffordanceTag);

	UPROPERTY()
	TWeakObjectPtr<UUWInteractionAnimComponent> BoundComponent;
};
