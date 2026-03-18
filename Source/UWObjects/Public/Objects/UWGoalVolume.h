// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "UWGoalVolume.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class AUWBall;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWGoalScoredDelegate, int32, ScoringTeam, APawn*, Scorer, int32, Points);

/**
 * AUWGoalVolume - Scoring zone that detects ball entry.
 * When an AUWBall enters the volume, the opposing team scores.
 * TeamIndex indicates which team DEFENDS this goal.
 */
UCLASS(BlueprintType)
class UWOBJECTS_API AUWGoalVolume : public AActor
{
	GENERATED_BODY()

public:
	AUWGoalVolume();

	// ========== Components ==========

	/** Trigger volume for goal detection */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Goal")
	TObjectPtr<UBoxComponent> GoalTrigger;

	/** Optional visual representation of the goal */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "UW|Goal")
	TObjectPtr<UStaticMeshComponent> GoalMesh;

	// ========== Goal Settings ==========

	/** Which team DEFENDS this goal (scoring goes to the OTHER team) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Goal|Settings")
	int32 TeamIndex = 0;

	/** Points awarded per goal */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Goal|Settings", meta = (ClampMin = "1"))
	int32 PointsPerGoal = 1;

	/** Cooldown period after a goal to prevent double-counting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Goal|Settings", meta = (ClampMin = "0.0"))
	float GoalCooldown = 3.0f;

	/** Location to reset the ball after a goal is scored */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Goal|Settings")
	FVector BallResetLocation = FVector::ZeroVector;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Goal|Events")
	FUWGoalScoredDelegate OnGoalScored;

protected:
	virtual void BeginPlay() override;

private:
	/** Whether the goal is currently on cooldown */
	bool bOnCooldown = false;

	/** Timer handle for goal cooldown */
	FTimerHandle CooldownTimerHandle;

	/** Called when an actor overlaps the goal trigger */
	UFUNCTION()
	void OnGoalOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Process a goal scored by the given ball */
	void ScoreGoal(AUWBall* Ball);

	/** Reset the cooldown so the goal can be triggered again */
	void ResetCooldown();
};
