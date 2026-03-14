// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWCounter.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWCounterChangedDelegate, AUWCounter*, Counter, int32, NewCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWCounterTargetDelegate, AUWCounter*, Counter);

/**
 * UWCounter - Counts events and fires at thresholds.
 * Increments/decrements via Blueprint calls or incoming signals.
 * Sends signals when count changes or target is reached.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWCounter : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWCounter();

	// ========== Settings ==========

	/** Target count to trigger the TargetReached event */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Counter|Settings", meta = (ClampMin = "1"))
	int32 TargetCount = 5;

	/** If true, reset to zero (or TargetCount if counting down) when target is reached */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Counter|Settings")
	bool bResetOnTarget = false;

	/** If true, counts down from TargetCount toward zero instead of counting up */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Counter|Settings")
	bool bCountDown = false;

	/** Minimum value the counter can reach (default 0) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Counter|Settings")
	int32 MinCount = 0;

	/** Maximum value the counter can reach (default 999) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Counter|Settings")
	int32 MaxCount = 999;

	// ========== State ==========

	/** Current count value */
	UPROPERTY(BlueprintReadOnly, Category = "UW Counter|State", ReplicatedUsing = OnRep_CurrentCount)
	int32 CurrentCount = 0;

	/** Get the current count */
	UFUNCTION(BlueprintPure, Category = "UW Counter|State")
	int32 GetCount() const { return CurrentCount; }

	/** Get the target count */
	UFUNCTION(BlueprintPure, Category = "UW Counter|State")
	int32 GetTargetCount() const { return TargetCount; }

	/** Get progress toward target as 0.0 to 1.0 */
	UFUNCTION(BlueprintPure, Category = "UW Counter|State")
	float GetProgress() const;

	/** Has the target been reached? */
	UFUNCTION(BlueprintPure, Category = "UW Counter|State")
	bool HasReachedTarget() const;

	// ========== Events ==========

	/** Called whenever the count changes */
	UPROPERTY(BlueprintAssignable, Category = "UW Counter|Events")
	FUWCounterChangedDelegate OnCountChanged;

	/** Called when the target count is reached */
	UPROPERTY(BlueprintAssignable, Category = "UW Counter|Events")
	FUWCounterTargetDelegate OnTargetReached;

	// ========== Control ==========

	/** Increment the counter by 1 (or by Amount if counting down, still +1 toward target) */
	UFUNCTION(BlueprintCallable, Category = "UW Counter|Control")
	void Increment();

	/** Decrement the counter by 1 */
	UFUNCTION(BlueprintCallable, Category = "UW Counter|Control")
	void Decrement();

	/** Set the counter to a specific value */
	UFUNCTION(BlueprintCallable, Category = "UW Counter|Control")
	void SetCount(int32 NewCount);

	// ========== Primitive Overrides ==========
	virtual void Reset() override;
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Counter|Events", meta = (DisplayName = "On Count Changed"))
	void K2_OnCountChanged(int32 NewCount);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Counter|Events", meta = (DisplayName = "On Target Reached"))
	void K2_OnTargetReached();

	UFUNCTION()
	void OnRep_CurrentCount();

private:
	/** Apply a new count, clamping and checking target */
	void ApplyCount(int32 NewCount);

	/** Send count changed signal to connected primitives */
	void BroadcastCountChanged();

	/** Send target reached signal to connected primitives */
	void BroadcastTargetReached();
};
