// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_ExecutePCG.generated.h"

class UPCGComponent;

/**
 * FlowNode that triggers PCG graph generation on a target actor.
 * Bridges PCG procedural content into FlowGraph visual scripting.
 *
 * Input pins:
 *   - Generate: trigger PCG generation on the target
 *   - Cleanup: remove generated content
 *
 * Output pins:
 *   - OnGenerated: fires when generation completes
 *   - OnCleaned: fires after cleanup
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Execute PCG", Keywords = "pcg procedural generate"))
class UWFLOWNODES_API UUWFlowNode_ExecutePCG : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_ExecutePCG();

	// UFlowNode interface
	virtual void ExecuteInput(const FName& PinName) override;
	virtual void Cleanup() override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif

	/** Actor that owns the PCGComponent to trigger */
	UPROPERTY(EditAnywhere, Category = "PCG")
	TSoftObjectPtr<AActor> TargetActor;

	/** Force regeneration even if already generated */
	UPROPERTY(EditAnywhere, Category = "PCG")
	bool bForceRegenerate = false;

	/** Remove spawned components during cleanup (not just instances) */
	UPROPERTY(EditAnywhere, Category = "PCG")
	bool bRemoveComponentsOnCleanup = false;

protected:
	UPROPERTY()
	TWeakObjectPtr<UPCGComponent> CachedPCGComponent;

	void OnPCGGenerationComplete(UPCGComponent* Component);

	FDelegateHandle GeneratedDelegateHandle;
};
