// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_Gate.generated.h"

/**
 * Gate node that passes through only when open.
 * Inputs: Enter, Open, Close, Toggle
 * Output: Out (fires when Enter is triggered and gate is open)
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Gate"))
class UWFLOWNODES_API UUWFlowNode_Gate : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_Gate();

	/** Whether the gate starts open */
	UPROPERTY(EditAnywhere, Category = "UW Utility")
	bool bStartOpen = false;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif

private:
	bool bIsOpen = false;
};
