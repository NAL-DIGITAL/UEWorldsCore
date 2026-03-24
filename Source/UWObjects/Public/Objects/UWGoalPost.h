// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWGoalPost.generated.h"

class UStaticMeshComponent;
class UBoxComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWGoalPostScoredDelegate, AUWGoalPost*, GoalPost, int32, TeamID, AActor*, ScoringActor);

/**
 * UWGoalPost - Scoring goal for ball sports.
 * Detects when a ball (tagged UW.Object.Ball) enters the goal volume
 * and awards points to the assigned team.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWGoalPost : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWGoalPost();

	// ========== Components ==========

	/** Visual mesh for the goal frame */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GoalMesh;

	/** Trigger volume for goal detection */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> GoalTrigger;

	// ========== Settings ==========

	/** Team that scores when ball enters this goal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GoalPost|Settings")
	int32 TeamID = 0;

	/** Size of the goal trigger area */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GoalPost|Settings")
	FVector GoalSize = FVector(50.0f, 200.0f, 150.0f);

	/** Points awarded per goal */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GoalPost|Settings", meta = (ClampMin = "1"))
	int32 ScoreValue = 1;

	/** If true, only actors with UW.Object.Ball tag trigger scoring */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GoalPost|Settings")
	bool bRequiresBall = true;

	/** Cooldown between goals (prevents double-scoring) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GoalPost|Settings", meta = (ClampMin = "0.0"))
	float GoalCooldown = 2.0f;

	// ========== State ==========

	/** Total goals scored at this post */
	UPROPERTY(BlueprintReadOnly, Category = "UW GoalPost|State", Replicated)
	int32 TotalGoals = 0;

	/** Get total goals */
	UFUNCTION(BlueprintPure, Category = "UW GoalPost|State")
	int32 GetTotalGoals() const { return TotalGoals; }

	// ========== Events ==========

	/** Called when a goal is scored */
	UPROPERTY(BlueprintAssignable, Category = "UW GoalPost|Events")
	FUWGoalPostScoredDelegate OnGoalScored;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW GoalPost|Events", meta = (DisplayName = "On Goal Scored"))
	void K2_OnGoalScored(int32 ScoringTeamID, AActor* ScoringActor);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW GoalPost|Events", meta = (DisplayName = "Play Goal Effect"))
	void K2_PlayGoalEffect();

	UFUNCTION()
	void OnGoalOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	/** Timestamp of last goal for cooldown */
	float LastGoalTime = -100.0f;

	/** Check if the actor qualifies as a ball */
	bool IsBallActor(AActor* Actor) const;

	/** Process a goal event */
	void ProcessGoal(AActor* ScoringActor);
};
