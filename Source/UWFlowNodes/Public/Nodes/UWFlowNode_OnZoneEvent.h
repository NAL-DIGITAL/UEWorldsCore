// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_OnZoneEvent.generated.h"

class AUWZone;

/**
 * Event/listener node that fires when actors enter or exit a UWZone.
 * This node starts listening on ExecuteInput and stays active.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "On Zone Event"))
class UWFLOWNODES_API UUWFlowNode_OnZoneEvent : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_OnZoneEvent();

	/** PrimitiveID of the AUWZone to listen to */
	UPROPERTY(EditAnywhere, Category = "UW Zone")
	FName ZoneID;

protected:
	virtual void ExecuteInput(const FName& PinName) override;
	virtual void Cleanup() override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif

private:
	UPROPERTY()
	TWeakObjectPtr<AUWZone> BoundZone;

	UFUNCTION()
	void OnActorEntered(AUWZone* Zone, AActor* Actor);

	UFUNCTION()
	void OnActorExited(AUWZone* Zone, AActor* Actor);
};
