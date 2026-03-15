// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "UWRpaiTask_Patrol.generated.h"

/**
 * UWRpaiTask_Patrol - RPAI action task that moves the NPC along patrol waypoints.
 *
 * Uses UWRpaiStateAdapter's patrol points. Advances to the next waypoint
 * on completion, then finishes so the planner can re-evaluate.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Patrol"))
class UUWRpaiTask_Patrol : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	/** Acceptance radius for reaching a waypoint */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "10.0"))
	float AcceptanceRadius = 100.0f;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	FVector CurrentWaypoint = FVector::ZeroVector;
	bool bMoving = false;
};
