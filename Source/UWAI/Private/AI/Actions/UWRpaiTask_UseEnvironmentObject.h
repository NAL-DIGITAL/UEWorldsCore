// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "UWRpaiTask_UseEnvironmentObject.generated.h"

class UUWAffordanceRuleSet;

/**
 * UWRpaiTask_UseEnvironmentObject — contextual interaction with environment.
 * Uses UWAffordanceRuleSet to match NPC state + object tags → action.
 * Example: COMBAT + CHAIR + UNARMED → grab chair as weapon.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Use Environment Object"))
class UUWRpaiTask_UseEnvironmentObject : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	/** Radius to scan for usable objects */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "100.0"))
	float ScanRadius = 500.0f;

	/** Affordance rules to evaluate */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	TObjectPtr<UUWAffordanceRuleSet> AffordanceRules = nullptr;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	UPROPERTY()
	TObjectPtr<AActor> ChosenObject = nullptr;

	bool bMovingToObject = false;
};
