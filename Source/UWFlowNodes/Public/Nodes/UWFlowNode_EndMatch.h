// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_EndMatch.generated.h"

class UUWMatchFlowSubsystem;

/**
 * Transition match to PostMatch phase.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "End Match"))
class UWFLOWNODES_API UUWFlowNode_EndMatch : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_EndMatch();

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};
