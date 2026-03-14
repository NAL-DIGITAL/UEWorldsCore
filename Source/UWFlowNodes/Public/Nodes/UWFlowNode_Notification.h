// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_Notification.generated.h"

class UUWHUDSubsystem;

/**
 * Show a notification message via the HUD subsystem.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Show Notification"))
class UWFLOWNODES_API UUWFlowNode_Notification : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_Notification();

	/** Message text to display */
	UPROPERTY(EditAnywhere, Category = "UW World")
	FText Message;

	/** Duration in seconds to show the notification */
	UPROPERTY(EditAnywhere, Category = "UW World", meta = (ClampMin = "0.0"))
	float Duration = 3.0f;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
