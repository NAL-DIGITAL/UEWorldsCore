// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "GameplayTagContainer.h"
#include "UWRpaiTask_UseAbility.generated.h"

/**
 * UWRpaiTask_UseAbility — activate a GAS ability from CombatProfile.AvailableAbilities.
 * Selects the best ability based on range and cooldown readiness.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Use Ability"))
class UUWRpaiTask_UseAbility : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	/** Ability tag to activate (matched against owned abilities) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FGameplayTag AbilityTag;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	bool bAbilityActivated = false;
};
