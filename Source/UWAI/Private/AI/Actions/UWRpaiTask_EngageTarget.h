// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "UWRpaiTask_EngageTarget.generated.h"

/**
 * UWRpaiTask_EngageTarget - Move toward and engage the current target using
 * the Attack Manager's Kung-Fu Circle slot system.
 *
 * Reads TargetActor from RPAI state, requests a combat slot from
 * UUWAttackManagerSubsystem, then moves to the assigned slot position.
 * If denied due to distance, approaches the target first and retries.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Engage Target"))
class UUWRpaiTask_EngageTarget : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	/** Distance to maintain from target during combat (used as fallback if no slot) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "50.0"))
	float EngageDistance = 200.0f;

	/** How often to re-evaluate target position and retry slot requests (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.1"))
	float ReEvaluateInterval = 0.5f;

	/** Grid weight consumed when requesting a slot (higher = fewer NPCs can surround) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "1"))
	int32 GridWeight = 4;

	/** Tolerance distance for considering the NPC "at" its slot position */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "10.0"))
	float SlotArrivalTolerance = 80.0f;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	TWeakObjectPtr<AActor> TargetActor;
	float ReEvalTimer = 0.0f;
	bool bHasSlot = false;
};
