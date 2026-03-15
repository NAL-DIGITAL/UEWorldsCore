// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "UWRpaiTask_Flee.generated.h"

/**
 * UWRpaiTask_Flee - Move away from the threat source.
 *
 * Picks a point opposite the target and navigates there.
 * Used when health drops below threshold or facing overwhelming odds.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Flee"))
class UUWRpaiTask_Flee : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	/** How far to flee from the threat */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "100.0"))
	float FleeDistance = 1000.0f;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	bool bMoving = false;
};
