// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_StartMatch.generated.h"

class UUWMatchFlowSubsystem;

/**
 * Transition match to InProgress phase.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Start Match"))
class UWFLOWNODES_API UUWFlowNode_StartMatch : public UFlowNode
{
	GENERATED_UCLASS_BODY()

protected:
	virtual void ExecuteInput(const FName& PinName) override;
};
