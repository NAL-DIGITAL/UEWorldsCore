// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_Delay.generated.h"

/**
 * Configurable delay node using world timer.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Delay"))
class UWFLOWNODES_API UUWFlowNode_Delay : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_Delay();

	/** Duration of the delay in seconds */
	UPROPERTY(EditAnywhere, Category = "UW Utility", meta = (ClampMin = "0.0"))
	float DelaySeconds = 1.0f;

protected:
	virtual void ExecuteInput(const FName& PinName) override;
	virtual void Cleanup() override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif

private:
	FTimerHandle DelayTimerHandle;

	void OnDelayFinished();
};
