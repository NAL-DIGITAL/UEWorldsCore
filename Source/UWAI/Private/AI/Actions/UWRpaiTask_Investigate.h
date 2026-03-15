// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "UWRpaiTask_Investigate.generated.h"

/**
 * UWRpaiTask_Investigate - Move to the last known stimulus location.
 *
 * Reads investigate point from UWAIMemoryComponent, navigates there,
 * pauses briefly to "look around", then completes.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Investigate"))
class UUWRpaiTask_Investigate : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "10.0"))
	float AcceptanceRadius = 150.0f;

	/** How long to pause at the investigate point (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "0.0"))
	float InvestigateDuration = 3.0f;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	enum class EPhase : uint8 { Moving, Investigating, Done };
	EPhase Phase = EPhase::Moving;
	float InvestigateTimer = 0.0f;
};
