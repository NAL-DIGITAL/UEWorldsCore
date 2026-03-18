// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "UWRpaiTask_CoverShoot.generated.h"

/**
 * UWRpaiTask_CoverShoot — peek from cover, fire, duck back.
 * Requires NPC to already be in cover (typically preceded by FindCover).
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Cover Shoot"))
class UUWRpaiTask_CoverShoot : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.5"))
	float PeekDuration = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.5"))
	float HideDuration = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.1"))
	float FireRate = 0.8f;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	bool bPeeking = true;
	float StateTimer = 0.0f;
	float FireTimer = 0.0f;
};
