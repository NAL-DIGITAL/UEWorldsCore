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
	GENERATED_UCLASS_BODY()

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};
