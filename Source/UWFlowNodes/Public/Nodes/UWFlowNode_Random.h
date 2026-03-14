// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_Random.generated.h"

/**
 * Random routing node. Picks a random output from a configurable range.
 * Has 4 fixed output pins (Out_0..Out_3); NumOutputs controls how many are used.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Random"))
class UWFLOWNODES_API UUWFlowNode_Random : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_Random();

	/** Number of outputs to use (1..4) */
	UPROPERTY(EditAnywhere, Category = "UW Utility", meta = (ClampMin = "1", ClampMax = "4"))
	int32 NumOutputs = 2;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
