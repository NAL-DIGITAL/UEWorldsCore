// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Nodes/FlowNode.h"
#include "UWFlowNode_ApplyEffect.generated.h"

class UGameplayEffect;
class UAbilitySystemComponent;

/**
 * Apply a Gameplay Effect to a target found by PrimitiveID.
 */
UCLASS(NotBlueprintable, meta = (DisplayName = "Apply Effect"))
class UWFLOWNODES_API UUWFlowNode_ApplyEffect : public UFlowNode
{
	GENERATED_BODY()

public:
	UUWFlowNode_ApplyEffect();

	/** Gameplay Effect class to apply */
	UPROPERTY(EditAnywhere, Category = "UW Zone")
	TSubclassOf<UGameplayEffect> EffectClass;

	/** PrimitiveID of the target actor (resolved via UWSubsystem) */
	UPROPERTY(EditAnywhere, Category = "UW Zone")
	FName TargetPrimitiveID;

protected:
	virtual void ExecuteInput(const FName& PinName) override;

#if WITH_EDITOR
	virtual FString GetNodeDescription() const override;
#endif
};
