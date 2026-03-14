// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWGameTimer.generated.h"

UENUM(BlueprintType)
enum class EUWTimerMode : uint8
{
	/** Counts down from Duration, fires once at zero */
	Countdown,
	/** Fires at every Interval, loops continuously */
	Repeating,
	/** Counts up indefinitely (or until stopped) */
	Stopwatch
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWGameTimerDelegate, AUWGameTimer*, Timer);

/**
 * UWGameTimer - Countdown, repeating, or stopwatch timer primitive.
 * Can be started, stopped, paused, resumed, and reset.
 * Responds to incoming signals and fires signals on timer events.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWGameTimer : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWGameTimer();

	// ========== Settings ==========

	/** Timer behavior mode */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GameTimer|Settings")
	EUWTimerMode TimerMode = EUWTimerMode::Countdown;

	/** Duration in seconds (countdown length, or repeating interval) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GameTimer|Settings", meta = (ClampMin = "0.01"))
	float Duration = 30.0f;

	/** Auto-start on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GameTimer|Settings")
	bool bAutoStart = false;

	/** For countdown: restart after reaching zero. For repeating: keep looping. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GameTimer|Settings")
	bool bLoop = false;

	/** Interval in seconds for OnTimerTick signal (0 = disabled) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW GameTimer|Settings", meta = (ClampMin = "0.0"))
	float TickInterval = 1.0f;

	// ========== State ==========

	/** Current time value (counts down for Countdown, counts up for Stopwatch) */
	UPROPERTY(BlueprintReadOnly, Category = "UW GameTimer|State", ReplicatedUsing = OnRep_CurrentTime)
	float CurrentTime = 0.0f;

	/** Is the timer currently running? */
	UPROPERTY(BlueprintReadOnly, Category = "UW GameTimer|State", Replicated)
	bool bIsRunning = false;

	/** Is the timer currently running? */
	UFUNCTION(BlueprintPure, Category = "UW GameTimer|State")
	bool IsRunning() const { return bIsRunning; }

	/** Get remaining time (meaningful for Countdown) */
	UFUNCTION(BlueprintPure, Category = "UW GameTimer|State")
	float GetRemainingTime() const;

	/** Get elapsed time since timer started */
	UFUNCTION(BlueprintPure, Category = "UW GameTimer|State")
	float GetElapsedTime() const;

	/** Get a formatted time string (MM:SS) */
	UFUNCTION(BlueprintPure, Category = "UW GameTimer|State")
	FString GetFormattedTime() const;

	/** Get progress as 0-1 (for Countdown: 1=full, 0=done; for Stopwatch: elapsed/duration) */
	UFUNCTION(BlueprintPure, Category = "UW GameTimer|State")
	float GetProgress() const;

	// ========== Events ==========

	/** Called when timer starts */
	UPROPERTY(BlueprintAssignable, Category = "UW GameTimer|Events")
	FUWGameTimerDelegate OnTimerStarted;

	/** Called when timer fires (countdown reaches 0, or repeating fires) */
	UPROPERTY(BlueprintAssignable, Category = "UW GameTimer|Events")
	FUWGameTimerDelegate OnTimerFired;

	/** Called when timer is stopped */
	UPROPERTY(BlueprintAssignable, Category = "UW GameTimer|Events")
	FUWGameTimerDelegate OnTimerStopped;

	// ========== Control ==========

	/** Start the timer */
	UFUNCTION(BlueprintCallable, Category = "UW GameTimer|Control")
	void Start();

	/** Stop the timer */
	UFUNCTION(BlueprintCallable, Category = "UW GameTimer|Control")
	void Stop();

	/** Pause the timer (retains current time) */
	UFUNCTION(BlueprintCallable, Category = "UW GameTimer|Control")
	void Pause();

	/** Resume a paused timer */
	UFUNCTION(BlueprintCallable, Category = "UW GameTimer|Control")
	void Resume();

	// ========== Primitive Overrides ==========
	virtual void Reset() override;
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW GameTimer|Events", meta = (DisplayName = "On Timer Started"))
	void K2_OnTimerStarted();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW GameTimer|Events", meta = (DisplayName = "On Timer Fired"))
	void K2_OnTimerFired();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW GameTimer|Events", meta = (DisplayName = "On Timer Stopped"))
	void K2_OnTimerStopped();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW GameTimer|Events", meta = (DisplayName = "On Timer Tick"))
	void K2_OnTimerTick(float TimeValue);

	UFUNCTION()
	void OnRep_CurrentTime();

private:
	/** Accumulator for tick interval signals */
	float TickAccumulator = 0.0f;

	/** Was the timer paused (vs stopped)? Used to differentiate Resume from Start */
	bool bIsPaused = false;

	/** Fire the timer event and send signals */
	void FireTimer();

	/** Send a tick signal */
	void SendTickSignal();

	/** Format seconds into MM:SS string */
	static FString FormatTimeMMSS(float TimeSeconds);
};
