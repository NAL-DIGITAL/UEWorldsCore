// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_PlayCinematic.generated.h"

class AUWCinematicTrigger;

/**
 * Play or stop a cinematic via its trigger primitive ID.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Play Cinematic"))
class UWFLOWNODES_API UUWFlowNode_PlayCinematic : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_PlayCinematic();

	/** PrimitiveID of the AUWCinematicTrigger to play */
	UPROPERTY(EditAnywhere, Category = "UW World")
	FName CinematicTriggerID;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
