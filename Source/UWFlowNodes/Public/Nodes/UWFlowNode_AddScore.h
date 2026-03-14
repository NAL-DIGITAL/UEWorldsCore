// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_AddScore.generated.h"

class UUWTeamSubsystem;

/**
 * Add score to a team or player.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Add Score"))
class UWFLOWNODES_API UUWFlowNode_AddScore : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_AddScore();

	/** Team ID to add score to (-1 for no team / player only) */
	UPROPERTY(EditAnywhere, Category = "UW Match")
	int32 TeamId = -1;

	/** Points to add */
	UPROPERTY(EditAnywhere, Category = "UW Match")
	int32 Points = 1;

	/** If true, add to individual player score instead of team */
	UPROPERTY(EditAnywhere, Category = "UW Match")
	bool bPlayerScore = true;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
