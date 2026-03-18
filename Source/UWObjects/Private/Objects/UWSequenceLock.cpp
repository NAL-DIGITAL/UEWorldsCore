// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWSequenceLock.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWObjects.h"

AUWSequenceLock::AUWSequenceLock()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
}

void AUWSequenceLock::BeginPlay()
{
	Super::BeginPlay();
}

void AUWSequenceLock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSequenceLock, bIsLocked);
}

void AUWSequenceLock::OnRep_IsLocked()
{
	if (!bIsLocked)
	{
		OnSequenceCorrect.Broadcast(this);
	}
}

void AUWSequenceLock::InputValue(int32 Value)
{
	// Cannot input if already unlocked
	if (!bIsLocked)
	{
		return;
	}

	if (IsDisabled() || !IsActive())
	{
		return;
	}

	// Cannot input if in failed/locked-out state
	if (bIsFailed)
	{
		return;
	}

	// Check attempt limit
	if (AttemptLimit > 0 && AttemptCount >= AttemptLimit)
	{
		UE_LOG(LogUWObjects, Verbose, TEXT("SequenceLock %s: Attempt limit reached (%d/%d)"),
			*GetName(), AttemptCount, AttemptLimit);
		return;
	}

	// Check max input length
	if (CurrentInput.Num() >= MaxInputLength)
	{
		Fail();
		return;
	}

	// Append the value
	CurrentInput.Add(Value);

	// Fire input event
	OnValueInput.Broadcast(this, Value);
	K2_OnValueInput(Value);

	UE_LOG(LogUWObjects, Verbose, TEXT("SequenceLock %s: Input %d (progress %d/%d)"),
		*GetName(), Value, CurrentInput.Num(), CorrectSequence.Num());

	// Empty correct sequence means nothing can match
	if (CorrectSequence.Num() == 0)
	{
		Fail();
		return;
	}

	// Check if the current input matches the correct sequence prefix
	const int32 InputIndex = CurrentInput.Num() - 1;

	if (InputIndex < CorrectSequence.Num())
	{
		if (CurrentInput[InputIndex] != CorrectSequence[InputIndex])
		{
			// Mismatch at this position
			Fail();
			return;
		}

		// Prefix matches — check if full sequence completed
		if (CurrentInput.Num() == CorrectSequence.Num())
		{
			Unlock();
		}
		// else: partial match, keep accepting input
	}
	else
	{
		// Input exceeds sequence length
		Fail();
	}
}

void AUWSequenceLock::Unlock()
{
	bIsLocked = false;
	bIsFailed = false;

	OnSequenceCorrect.Broadcast(this);
	K2_OnSequenceCorrect();

	// Send signal to connected primitives
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("Unlocked"));
	Payload.bBoolValue = true;
	Payload.Value = 1.0f;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("Unlocked")), Payload);

	UE_LOG(LogUWObjects, Log, TEXT("SequenceLock %s: UNLOCKED after %d attempts"),
		*GetName(), AttemptCount + 1);
}

void AUWSequenceLock::Fail()
{
	AttemptCount++;
	bIsFailed = true;

	OnSequenceFailed.Broadcast(this);
	K2_OnSequenceFailed();

	// Send failure signal
	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("SequenceFailed"));
	Payload.bBoolValue = false;
	Payload.Value = static_cast<float>(AttemptCount);
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("SequenceFailed")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("SequenceLock %s: Failed attempt %d"),
		*GetName(), AttemptCount);

	// Auto-reset after delay if configured
	if (bResetOnWrong)
	{
		if (ResetDelay > 0.0f && GetWorld())
		{
			GetWorld()->GetTimerManager().SetTimer(
				ResetTimerHandle,
				this,
				&AUWSequenceLock::DoDelayedReset,
				ResetDelay,
				false
			);
		}
		else
		{
			DoDelayedReset();
		}
	}
}

void AUWSequenceLock::DoDelayedReset()
{
	ResetInput();
}

void AUWSequenceLock::ResetInput()
{
	CurrentInput.Empty();
	bIsFailed = false;

	OnLockReset.Broadcast(this);
	K2_OnLockReset();

	UE_LOG(LogUWObjects, Verbose, TEXT("SequenceLock %s: Input reset"), *GetName());
}

void AUWSequenceLock::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Input")))
	{
		InputValue(static_cast<int32>(Payload.Value));
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		ResetInput();
	}
	else if (SignalName == FName(TEXT("ForceUnlock")))
	{
		if (bIsLocked)
		{
			CurrentInput = CorrectSequence;
			Unlock();
		}
	}
}

void AUWSequenceLock::Reset()
{
	Super::Reset();

	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(ResetTimerHandle);
	}

	CurrentInput.Empty();
	AttemptCount = 0;
	bIsLocked = true;
	bIsFailed = false;
}
