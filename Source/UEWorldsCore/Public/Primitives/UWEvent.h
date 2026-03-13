// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Core/UWTypes.h"
#include "UWEvent.generated.h"

class AUWZone;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWEventExecutedDelegate, AUWEvent*, Event, AActor*, Instigator);

/**
 * UWEvent - Atomic world change primitive.
 * Executes a list of effects when triggered.
 * Declarative: describes WHAT should happen, not HOW.
 */
UCLASS(Blueprintable)
class UEWORLDSCORE_API AUWEvent : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWEvent();

	// ========== Effects ==========

	/** List of effects to execute */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Event|Effects")
	TArray<FUWEventEffectDef> Effects;

	// ========== Timing ==========

	/** Delay before executing all effects */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Event|Timing", meta = (ClampMin = "0.0"))
	float ExecutionDelay = 0.0f;

	/** Duration for sustained effects (0 = instant) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Event|Timing", meta = (ClampMin = "0.0"))
	float Duration = 0.0f;

	// ========== Behavior ==========

	/** If true, event can only be executed once */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Event|Behavior")
	bool bSingleUse = false;

	/** If true, event can be executed while already running */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Event|Behavior")
	bool bAllowStacking = false;

	// ========== State ==========

	/** Has this event been executed? */
	UPROPERTY(BlueprintReadOnly, Category = "UW Event|State")
	bool bHasExecuted = false;

	/** Is the event currently executing? */
	UPROPERTY(BlueprintReadOnly, Category = "UW Event|State")
	bool bIsExecuting = false;

	/** Get the execution count */
	UFUNCTION(BlueprintPure, Category = "UW Event|State")
	int32 GetExecutionCount() const { return ExecutionCount; }

	/** Check if the event can be executed */
	UFUNCTION(BlueprintPure, Category = "UW Event|State")
	bool CanExecute() const;

	// ========== Events ==========

	/** Called when the event is executed */
	UPROPERTY(BlueprintAssignable, Category = "UW Event|Events")
	FUWEventExecutedDelegate OnEventExecuted;

	/** Called when the event completes (for duration-based events) */
	UPROPERTY(BlueprintAssignable, Category = "UW Event|Events")
	FUWEventExecutedDelegate OnEventCompleted;

	// ========== Execution ==========

	/** Execute the event */
	UFUNCTION(BlueprintCallable, Category = "UW Event|Execution")
	void Execute(AActor* EventInstigator = nullptr);

	/** Cancel a running event */
	UFUNCTION(BlueprintCallable, Category = "UW Event|Execution")
	void Cancel();

	/** Reset the event to initial state */
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Execute a single effect */
	virtual void ExecuteEffect(const FUWEventEffectDef& Effect, AActor* Instigator);

	/** Blueprint event for event executed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Event|Events", meta = (DisplayName = "On Event Executed"))
	void K2_OnEventExecuted(AActor* EventInstigator);

	/** Blueprint event for event completed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Event|Events", meta = (DisplayName = "On Event Completed"))
	void K2_OnEventCompleted(AActor* EventInstigator);

	/** Blueprint-implementable custom effect */
	UFUNCTION(BlueprintNativeEvent, Category = "UW Event|Effects")
	void ExecuteCustomEffect(const FUWEventEffectDef& Effect, AActor* EventInstigator);

private:
	/** Total execution count */
	UPROPERTY()
	int32 ExecutionCount = 0;

	/** Pending instigator for delayed execution */
	TWeakObjectPtr<AActor> PendingInstigator;

	/** Timer handle for delayed execution */
	FTimerHandle DelayedExecuteHandle;

	/** Timer handle for duration completion */
	FTimerHandle DurationHandle;

	/** Internal execution implementation */
	void Internal_Execute(AActor* Instigator);

	/** Called when duration completes */
	void OnDurationComplete();
};
