// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "UWRpaiTask_MeleeAttack.generated.h"

/**
 * UWRpaiTask_MeleeAttack — close-range melee attack on current target.
 *
 * Requests attack permission from UUWAttackManagerSubsystem before each
 * swing. Permission is released after each attack cooldown completes,
 * allowing other NPCs to take their turn.
 *
 * Scored higher when CombatProfile.PreferredRange is low (melee NPC).
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Melee Attack"))
class UUWRpaiTask_MeleeAttack : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "50.0"))
	float MeleeRange = 200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.1"))
	float AttackCooldown = 1.0f;

	/** Attack weight consumed when requesting permission to swing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "1"))
	int32 AttackWeight = 3;

	/** How often to retry attack permission when denied (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.1"))
	float RetryInterval = 0.3f;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	TWeakObjectPtr<AActor> TargetActor;
	float CooldownTimer = 0.0f;
	float RetryTimer = 0.0f;
	bool bHasAttackPermission = false;
};
