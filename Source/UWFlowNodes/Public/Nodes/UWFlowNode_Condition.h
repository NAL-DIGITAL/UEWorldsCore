// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "Conditions/UWCondition.h"
#include "UWFlowNode_Condition.generated.h"

/**
 * Evaluates a UUWCondition and branches True/False.
 * Input: In (evaluate), Context actor resolved from FlowNode identity.
 * Outputs: True, False
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Condition Branch"))
class UWFLOWNODES_API UUWFlowNode_Condition : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_Condition();

	/** The condition to evaluate */
	UPROPERTY(EditAnywhere, Instanced, Category = "UW Conditions")
	TObjectPtr<UUWCondition> Condition;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
