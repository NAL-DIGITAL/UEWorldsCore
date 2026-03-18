// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWSequenceLock.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSequenceLockValueInputDelegate, AUWSequenceLock*, Lock, int32, InputValue);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSequenceLockCorrectDelegate, AUWSequenceLock*, Lock);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSequenceLockFailedDelegate, AUWSequenceLock*, Lock);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSequenceLockResetDelegate, AUWSequenceLock*, Lock);

/**
 * UWSequenceLock - Puzzle lock requiring a correct input sequence.
 * Supports code entry, pattern matching, attempt limits, and auto-reset on failure.
 * Sends signals on unlock via inherited signal system.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWSequenceLock : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWSequenceLock();

	// ========== Settings ==========

	/** The correct sequence that must be entered to unlock */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SequenceLock|Settings")
	TArray<int32> CorrectSequence;

	/** Maximum number of inputs before auto-fail */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SequenceLock|Settings", meta = (ClampMin = "1"))
	int32 MaxInputLength = 10;

	/** If true, resets the input on wrong entry */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SequenceLock|Settings")
	bool bResetOnWrong = true;

	/** Delay before auto-reset after failure (seconds) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SequenceLock|Settings", meta = (ClampMin = "0.0"))
	float ResetDelay = 1.0f;

	/** Maximum number of attempts (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW SequenceLock|Settings", meta = (ClampMin = "0"))
	int32 AttemptLimit = 0;

	// ========== State ==========

	/** Current input sequence so far */
	UPROPERTY(BlueprintReadOnly, Category = "UW SequenceLock|State")
	TArray<int32> CurrentInput;

	/** Number of failed attempts so far */
	UPROPERTY(BlueprintReadOnly, Category = "UW SequenceLock|State")
	int32 AttemptCount = 0;

	/** Whether the lock is still locked */
	UPROPERTY(BlueprintReadOnly, Category = "UW SequenceLock|State", ReplicatedUsing = OnRep_IsLocked)
	bool bIsLocked = true;

	/** Whether the lock is in a failed/lockout state */
	UPROPERTY(BlueprintReadOnly, Category = "UW SequenceLock|State")
	bool bIsFailed = false;

	// ========== Functions ==========

	/** Add a value to the input sequence and check for match */
	UFUNCTION(BlueprintCallable, Category = "UW SequenceLock|Control")
	void InputValue(int32 Value);

	/** Reset the current input and state */
	UFUNCTION(BlueprintCallable, Category = "UW SequenceLock|Control")
	void ResetInput();

	/** Is the lock currently unlocked? */
	UFUNCTION(BlueprintPure, Category = "UW SequenceLock|State")
	bool IsUnlocked() const { return !bIsLocked; }

	/** How many correct inputs have been entered so far */
	UFUNCTION(BlueprintPure, Category = "UW SequenceLock|State")
	int32 GetCurrentProgress() const { return CurrentInput.Num(); }

	/** Get the number of values in the correct sequence */
	UFUNCTION(BlueprintPure, Category = "UW SequenceLock|State")
	int32 GetSequenceLength() const { return CorrectSequence.Num(); }

	// ========== Events ==========

	/** Called when a value is input */
	UPROPERTY(BlueprintAssignable, Category = "UW SequenceLock|Events")
	FUWSequenceLockValueInputDelegate OnValueInput;

	/** Called when the full correct sequence is entered */
	UPROPERTY(BlueprintAssignable, Category = "UW SequenceLock|Events")
	FUWSequenceLockCorrectDelegate OnSequenceCorrect;

	/** Called when a wrong input is detected */
	UPROPERTY(BlueprintAssignable, Category = "UW SequenceLock|Events")
	FUWSequenceLockFailedDelegate OnSequenceFailed;

	/** Called when the lock is reset */
	UPROPERTY(BlueprintAssignable, Category = "UW SequenceLock|Events")
	FUWSequenceLockResetDelegate OnLockReset;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SequenceLock|Events", meta = (DisplayName = "On Value Input"))
	void K2_OnValueInput(int32 Value);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SequenceLock|Events", meta = (DisplayName = "On Sequence Correct"))
	void K2_OnSequenceCorrect();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SequenceLock|Events", meta = (DisplayName = "On Sequence Failed"))
	void K2_OnSequenceFailed();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW SequenceLock|Events", meta = (DisplayName = "On Lock Reset"))
	void K2_OnLockReset();

	UFUNCTION()
	void OnRep_IsLocked();

private:
	/** Timer handle for delayed reset after failure */
	FTimerHandle ResetTimerHandle;

	/** Called when the full correct sequence is matched */
	void Unlock();

	/** Called when input does not match */
	void Fail();

	/** Delayed reset callback */
	void DoDelayedReset();
};
