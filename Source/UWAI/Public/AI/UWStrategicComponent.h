// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UWStrategicComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWGoalChangedDelegate,
	FGameplayTag, OldGoal, FGameplayTag, NewGoal);

/**
 * UUWStrategicComponent — High-level goal management (Tier 3).
 *
 * Periodically evaluates what the NPC should be doing at a strategic level,
 * based on personality, opinions, emotional state, and context.
 *
 * Goal evaluation considers:
 *   - Health low + high fear → survival goal
 *   - High Rivalry + high Assertiveness → competitive goal
 *   - High Warmth + nearby friendlies → social goal
 *   - Default → role-based goal (patrol, guard, merchant)
 */
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class UWAI_API UUWStrategicComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWStrategicComponent();

	/** Current high-level goal tag. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|AI|Strategy")
	FGameplayTag CurrentGoal;

	/** Default goal when no other condition triggers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Strategy")
	FGameplayTag DefaultGoal;

	/** Evaluate and potentially change strategic goal. */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Strategy")
	void EvaluateGoals();

	/** Set goal externally (e.g., from quest or dialogue system). */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Strategy")
	void SetGoal(FGameplayTag GoalTag);

	/** Goal evaluation interval in seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|AI|Strategy",
		meta = (ClampMin = 1.0))
	float EvalInterval = 10.0f;

	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Strategy")
	FUWGoalChangedDelegate OnGoalChanged;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
		FActorComponentTickFunction* ThisTickFunction) override;

private:
	float EvalTimer = 0.0f;
};
