// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "GameplayTagContainer.h"
#include "UWFlowNode_TeleportPlayer.generated.h"

/**
 * Teleport player(s) to a target point identified by tag.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Teleport Player"))
class UWFLOWNODES_API UUWFlowNode_TeleportPlayer : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_TeleportPlayer();

	/** Tag to find the target point */
	UPROPERTY(EditAnywhere, Category = "UW World")
	FGameplayTag TargetTag;

	/** If true, teleport all players; otherwise only the first player */
	UPROPERTY(EditAnywhere, Category = "UW World")
	bool bAllPlayers = false;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
