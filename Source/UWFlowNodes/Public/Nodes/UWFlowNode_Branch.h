// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "GameplayTagContainer.h"
#include "UWFlowNode_Branch.generated.h"

/**
 * Branch node that evaluates a GameplayTag condition on a primitive.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Branch (Tag Condition)"))
class UWFLOWNODES_API UUWFlowNode_Branch : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_Branch();

	/** GameplayTag to check for */
	UPROPERTY(EditAnywhere, Category = "UW Utility")
	FGameplayTag ConditionTag;

	/** Primitive ID to check (find via UWSubsystem) */
	UPROPERTY(EditAnywhere, Category = "UW Utility")
	FName TargetPrimitiveID;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
