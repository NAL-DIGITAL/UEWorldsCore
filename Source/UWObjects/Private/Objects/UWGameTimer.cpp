// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWGameTimer.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWGameTimer::AUWGameTimer()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
}

void AUWGameTimer::BeginPlay()
{
	Super::BeginPlay();

	// Initialize current time based on mode
	if (TimerMode == EUWTimerMode::Countdown)
	{
		CurrentTime = Duration;
	}
	else
	{
		CurrentTime = 0.0f;
	}

	if (bAutoStart)
	{
		Start();
	}
}

void AUWGameTimer::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// Timer logic (countdown, fire events, send signals) must only run on the authority.
	// Clients receive CurrentTime and bIsRunning via replication.
	if (!HasAuthority() || !bIsRunning)
	{
		return;
	}

	switch (TimerMode)
	{
	case EUWTimerMode::Countdown:
		{
			CurrentTime -= DeltaTime;

			// Tick interval
			if (TickInterval > 0.0f)
			{
				TickAccumulator += DeltaTime;
				while (TickAccumulator >= TickInterval)
				{
					TickAccumulator -= TickInterval;
					SendTickSignal();
				}
			}

			if (CurrentTime <= 0.0f)
			{
				CurrentTime = 0.0f;
				FireTimer();

				if (bLoop)
				{
					CurrentTime = Duration;
					TickAccumulator = 0.0f;
				}
				else
				{
					bIsRunning = false;
				}
			}
		}
		break;

	case EUWTimerMode::Repeating:
		{
			CurrentTime += DeltaTime;

			if (CurrentTime >= Duration)
			{
				CurrentTime -= Duration;
				FireTimer();

				if (!bLoop)
				{
					bIsRunning = false;
					CurrentTime = 0.0f;
				}
			}

			// Tick interval
			if (TickInterval > 0.0f)
			{
				TickAccumulator += DeltaTime;
				while (TickAccumulator >= TickInterval)
				{
					TickAccumulator -= TickInterval;
					SendTickSignal();
				}
			}
		}
		break;

	case EUWTimerMode::Stopwatch:
		{
			CurrentTime += DeltaTime;

			// Tick interval
			if (TickInterval > 0.0f)
			{
				TickAccumulator += DeltaTime;
				while (TickAccumulator >= TickInterval)
				{
					TickAccumulator -= TickInterval;
					SendTickSignal();
				}
			}

			// Stopwatch can optionally fire at Duration if set
			if (Duration > 0.0f && CurrentTime >= Duration)
			{
				FireTimer();

				if (bLoop)
				{
					CurrentTime = 0.0f;
					TickAccumulator = 0.0f;
				}
				else
				{
					bIsRunning = false;
				}
			}
		}
		break;
	}
}

void AUWGameTimer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWGameTimer, CurrentTime);
	DOREPLIFETIME(AUWGameTimer, bIsRunning);
}

void AUWGameTimer::OnRep_CurrentTime()
{
	// Client-side: UI can read CurrentTime directly
}

void AUWGameTimer::Start()
{
	if (IsDisabled())
	{
		return;
	}

	// Reset time based on mode
	if (TimerMode == EUWTimerMode::Countdown)
	{
		CurrentTime = Duration;
	}
	else
	{
		CurrentTime = 0.0f;
	}

	TickAccumulator = 0.0f;
	bIsRunning = true;
	bIsPaused = false;

	OnTimerStarted.Broadcast(this);
	K2_OnTimerStarted();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("TimerStarted"));
	Payload.bBoolValue = true;
	Payload.Value = Duration;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("TimerStarted")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("GameTimer %s: Started (mode=%s, duration=%.1f)"),
		*GetName(), *UEnum::GetValueAsString(TimerMode), Duration);
}

void AUWGameTimer::Stop()
{
	if (!bIsRunning && !bIsPaused)
	{
		return;
	}

	bIsRunning = false;
	bIsPaused = false;

	OnTimerStopped.Broadcast(this);
	K2_OnTimerStopped();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("TimerStopped"));
	Payload.bBoolValue = false;
	Payload.Value = CurrentTime;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("TimerStopped")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("GameTimer %s: Stopped at %.1f"),
		*GetName(), CurrentTime);
}

void AUWGameTimer::Pause()
{
	if (!bIsRunning)
	{
		return;
	}

	bIsRunning = false;
	bIsPaused = true;

	UE_LOG(LogUWObjects, Verbose, TEXT("GameTimer %s: Paused at %.1f"),
		*GetName(), CurrentTime);
}

void AUWGameTimer::Resume()
{
	if (!bIsPaused)
	{
		return;
	}

	bIsRunning = true;
	bIsPaused = false;

	UE_LOG(LogUWObjects, Verbose, TEXT("GameTimer %s: Resumed at %.1f"),
		*GetName(), CurrentTime);
}

void AUWGameTimer::Reset()
{
	Super::Reset();

	bIsRunning = false;
	bIsPaused = false;
	TickAccumulator = 0.0f;

	if (TimerMode == EUWTimerMode::Countdown)
	{
		CurrentTime = Duration;
	}
	else
	{
		CurrentTime = 0.0f;
	}
}

float AUWGameTimer::GetRemainingTime() const
{
	if (TimerMode == EUWTimerMode::Countdown)
	{
		return FMath::Max(CurrentTime, 0.0f);
	}

	if (Duration > 0.0f)
	{
		if (TimerMode == EUWTimerMode::Repeating)
		{
			// For repeating, remaining until next fire (wrapping)
			return FMath::Max(Duration - FMath::Fmod(CurrentTime, Duration), 0.0f);
		}

		// For stopwatch, remaining until the single fire at Duration
		return FMath::Max(Duration - CurrentTime, 0.0f);
	}

	return 0.0f;
}

float AUWGameTimer::GetElapsedTime() const
{
	if (TimerMode == EUWTimerMode::Countdown)
	{
		return FMath::Max(Duration - CurrentTime, 0.0f);
	}

	return CurrentTime;
}

FString AUWGameTimer::GetFormattedTime() const
{
	if (TimerMode == EUWTimerMode::Countdown)
	{
		return FormatTimeMMSS(FMath::Max(CurrentTime, 0.0f));
	}

	return FormatTimeMMSS(CurrentTime);
}

float AUWGameTimer::GetProgress() const
{
	if (Duration <= 0.0f)
	{
		return 0.0f;
	}

	if (TimerMode == EUWTimerMode::Countdown)
	{
		// 1.0 = full, 0.0 = done
		return FMath::Clamp(CurrentTime / Duration, 0.0f, 1.0f);
	}

	// For stopwatch/repeating: 0.0 = start, 1.0 = done
	return FMath::Clamp(CurrentTime / Duration, 0.0f, 1.0f);
}

void AUWGameTimer::FireTimer()
{
	OnTimerFired.Broadcast(this);
	K2_OnTimerFired();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("TimerFired"));
	Payload.bBoolValue = true;
	Payload.Value = CurrentTime;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("TimerFired")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("GameTimer %s: Fired"), *GetName());
}

void AUWGameTimer::SendTickSignal()
{
	K2_OnTimerTick(CurrentTime);

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("TimerTick"));
	Payload.Value = CurrentTime;
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("TimerTick")), Payload);
}

FString AUWGameTimer::FormatTimeMMSS(float TimeSeconds)
{
	const int32 TotalSeconds = FMath::FloorToInt32(FMath::Max(TimeSeconds, 0.0f));
	const int32 Minutes = TotalSeconds / 60;
	const int32 Seconds = TotalSeconds % 60;
	return FString::Printf(TEXT("%02d:%02d"), Minutes, Seconds);
}

void AUWGameTimer::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Start")))
	{
		Start();
	}
	else if (SignalName == FName(TEXT("Stop")))
	{
		Stop();
	}
	else if (SignalName == FName(TEXT("Pause")))
	{
		Pause();
	}
	else if (SignalName == FName(TEXT("Resume")))
	{
		Resume();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
}
