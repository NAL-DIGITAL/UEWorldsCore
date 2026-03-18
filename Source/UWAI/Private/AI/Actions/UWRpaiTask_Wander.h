// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "UWRpaiTask_Wander.generated.h"

/**
 * UWRpaiTask_Wander — idle roaming behaviour.
 * Picks random navigable points near HomeLocation and walks to them.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Wander"))
class UUWRpaiTask_Wander : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "200.0"))
	float WanderRadius = 800.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "1.0"))
	float WaitTimeMin = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "1.0"))
	float WaitTimeMax = 5.0f;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	FVector HomeLocation = FVector::ZeroVector;
	float WaitTimer = 0.0f;
	float CurrentWaitTime = 0.0f;
	bool bWaiting = false;
};
