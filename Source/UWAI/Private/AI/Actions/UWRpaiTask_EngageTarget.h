// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "UWRpaiTask_EngageTarget.generated.h"

/**
 * UWRpaiTask_EngageTarget - Move toward and attack the current target.
 *
 * Reads TargetActor from RPAI state, moves into attack range, then
 * faces the target. Combat execution is handled by UWCombat's weapon
 * component — this task only manages movement and facing.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Engage Target"))
class UUWRpaiTask_EngageTarget : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	/** Distance to maintain from target during combat */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "50.0"))
	float EngageDistance = 200.0f;

	/** How often to re-evaluate target position (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.1"))
	float ReEvaluateInterval = 0.5f;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	TWeakObjectPtr<AActor> TargetActor;
	float ReEvalTimer = 0.0f;
};
