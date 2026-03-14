// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "GameplayTagContainer.h"
#include "UWFlowNode_SpawnActor.generated.h"

/**
 * Spawn an actor at a transform or tagged target point.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Spawn Actor"))
class UWFLOWNODES_API UUWFlowNode_SpawnActor : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_SpawnActor();

	/** Actor class to spawn */
	UPROPERTY(EditAnywhere, Category = "UW World")
	TSubclassOf<AActor> ActorClass;

	/** Transform to spawn at (used when bUseTargetPointTag is false) */
	UPROPERTY(EditAnywhere, Category = "UW World", meta = (EditCondition = "!bUseTargetPointTag"))
	FTransform SpawnTransform;

	/** If true, find a target point by tag instead of using SpawnTransform */
	UPROPERTY(EditAnywhere, Category = "UW World")
	bool bUseTargetPointTag = false;

	/** Tag to find the spawn target point */
	UPROPERTY(EditAnywhere, Category = "UW World", meta = (EditCondition = "bUseTargetPointTag"))
	FGameplayTag SpawnPointTag;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
