// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "Animation/UWAnimationTypes.h"
#include "UWFlowNode_SetAnimStyle.generated.h"

class UUWAnimationStyleComponent;

/**
 * Override or clear the animation style on the context actor's UUWAnimationStyleComponent.
 *
 * "In" pin: apply StyleOverride to the component.
 * "Clear" pin: remove any manual style override, returning to personality-driven style.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Set Anim Style"))
class UWFLOWNODES_API UUWFlowNode_SetAnimStyle : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_SetAnimStyle();

	/** The animation style parameters to force on the target */
	UPROPERTY(EditAnywhere, Category = "UW Animation")
	FUWAnimationStyleParams StyleOverride;

	/** If false, clear any existing override instead of applying StyleOverride */
	UPROPERTY(EditAnywhere, Category = "UW Animation")
	bool bUseOverride = true;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif

private:
	/** Find UUWAnimationStyleComponent on the flow owner or player pawn */
	UUWAnimationStyleComponent* FindStyleComponent() const;
};
