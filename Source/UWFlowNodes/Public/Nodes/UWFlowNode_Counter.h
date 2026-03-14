// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_Counter.generated.h"

/**
 * Counter node that fires when a threshold is reached.
 * Inputs: In (increment), Reset (reset to 0)
 * Output: Reached (fires when count >= Threshold)
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Counter"))
class UWFLOWNODES_API UUWFlowNode_Counter : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_Counter();

	/** Number of triggers required */
	UPROPERTY(EditAnywhere, Category = "UW Utility", meta = (ClampMin = "1"))
	int32 Threshold = 3;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif

private:
	int32 CurrentCount = 0;
};
