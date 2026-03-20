// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Composer/RpaiComposerActionTaskBase.h"
#include "GameplayTagContainer.h"
#include "UWRpaiTask_JoinSmartLocation.generated.h"

class AUWSmartLocation;

/**
 * UWRpaiTask_JoinSmartLocation — scan for nearby Smart Locations and join one.
 *
 * Used as an idle/ambient behavior: NPC searches for active locations within
 * ScanRadius, moves to the closest one with available capacity, and joins
 * as a participant. The NPC stays at the location until the script removes
 * them or the task is cancelled by a higher-priority goal.
 */
UCLASS(Blueprintable, meta = (DisplayName = "UW Join Smart Location"))
class UUWRpaiTask_JoinSmartLocation : public URpaiComposerActionTaskBase
{
	GENERATED_BODY()

public:
	/** Radius to scan for Smart Locations. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "500.0"))
	float ScanRadius = 3000.0f;

	/** How often to re-scan if no location found (seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "1.0"))
	float RescanInterval = 5.0f;

	/** Role tag this NPC will attempt to fill. If empty, tries all roles in order. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FGameplayTag PreferredRoleTag;

	/** Tags to filter which Smart Locations this NPC can join. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI")
	FGameplayTagContainer LocationFilterTags;

	/** Acceptance radius when moving to a location. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI", meta = (ClampMin = "50.0"))
	float ArrivalDistance = 150.0f;

protected:
	virtual void ReceiveStartActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveUpdateActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, float DeltaSeconds, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld) override;
	virtual void ReceiveCancelActionTask_Implementation(AAIController* ActionInstigator, URpaiState* CurrentState, FRpaiMemoryStruct ActionMemory, AActor* ActionTargetActor, UWorld* ActionWorld, bool bCancelShouldExitPlan) override;

private:
	/** Current target location. */
	TWeakObjectPtr<AUWSmartLocation> TargetLocation;

	/** Whether we've successfully joined. */
	bool bJoined = false;

	/** Timer for rescanning. */
	float RescanTimer = 0.0f;

	/** Try to find and select a Smart Location. Returns true if one was found. */
	bool ScanForLocation(AAIController* ActionInstigator, UWorld* ActionWorld);

	/** Attempt to join the target location. Returns true if joined. */
	bool TryJoin(AActor* NPC);
};
