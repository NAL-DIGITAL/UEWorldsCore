// Copyright NALWorlds Team. All Rights Reserved.

#include "Objects/UWCounter.h"
#include "Net/UnrealNetwork.h"
#include "UWObjects.h"

AUWCounter::AUWCounter()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
}

void AUWCounter::BeginPlay()
{
	Super::BeginPlay();

	// Initialize starting count based on direction
	if (bCountDown)
	{
		CurrentCount = TargetCount;
	}
	else
	{
		CurrentCount = 0;
	}
}

void AUWCounter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWCounter, CurrentCount);
}

void AUWCounter::OnRep_CurrentCount()
{
	OnCountChanged.Broadcast(this, CurrentCount);
}

float AUWCounter::GetProgress() const
{
	if (TargetCount == 0)
	{
		return 1.0f;
	}

	if (bCountDown)
	{
		// Counting down: progress = how far we've counted down from TargetCount to 0
		// TargetCount -> 0.0, 0 -> 1.0
		return FMath::Clamp(1.0f - (static_cast<float>(CurrentCount) / static_cast<float>(TargetCount)), 0.0f, 1.0f);
	}

	// Counting up: 0 -> 0.0, TargetCount -> 1.0
	return FMath::Clamp(static_cast<float>(CurrentCount) / static_cast<float>(TargetCount), 0.0f, 1.0f);
}

bool AUWCounter::HasReachedTarget() const
{
	if (bCountDown)
	{
		return CurrentCount <= 0;
	}

	return CurrentCount >= TargetCount;
}

void AUWCounter::Increment()
{
	if (IsDisabled())
	{
		return;
	}

	ApplyCount(CurrentCount + 1);
}

void AUWCounter::Decrement()
{
	if (IsDisabled())
	{
		return;
	}

	ApplyCount(CurrentCount - 1);
}

void AUWCounter::SetCount(int32 NewCount)
{
	if (IsDisabled())
	{
		return;
	}

	ApplyCount(NewCount);
}

void AUWCounter::ApplyCount(int32 NewCount)
{
	// Counter state mutations and signal broadcasts must only run on the authority.
	// Clients receive CurrentCount via OnRep_CurrentCount replication.
	if (!HasAuthority())
	{
		return;
	}

	const int32 ClampedCount = FMath::Clamp(NewCount, MinCount, MaxCount);

	if (ClampedCount == CurrentCount)
	{
		return;
	}

	CurrentCount = ClampedCount;
	BroadcastCountChanged();

	UE_LOG(LogUWObjects, Verbose, TEXT("Counter %s: Count = %d (target = %d)"),
		*GetName(), CurrentCount, TargetCount);

	// Check target condition
	bool bTargetHit = false;
	if (bCountDown)
	{
		bTargetHit = CurrentCount <= 0;
	}
	else
	{
		bTargetHit = CurrentCount >= TargetCount;
	}

	if (bTargetHit)
	{
		BroadcastTargetReached();

		if (bResetOnTarget)
		{
			if (bCountDown)
			{
				CurrentCount = TargetCount;
			}
			else
			{
				CurrentCount = 0;
			}
			BroadcastCountChanged();
		}
	}
}

void AUWCounter::BroadcastCountChanged()
{
	OnCountChanged.Broadcast(this, CurrentCount);
	K2_OnCountChanged(CurrentCount);

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("CountChanged"));
	Payload.Value = static_cast<float>(CurrentCount);
	Payload.bBoolValue = HasReachedTarget();
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("CountChanged")), Payload);
}

void AUWCounter::BroadcastTargetReached()
{
	OnTargetReached.Broadcast(this);
	K2_OnTargetReached();

	FUWSignalPayload Payload;
	Payload.SignalName = FName(TEXT("TargetReached"));
	Payload.bBoolValue = true;
	Payload.Value = static_cast<float>(CurrentCount);
	Payload.RelatedActor = this;
	SendSignal(FName(TEXT("TargetReached")), Payload);

	UE_LOG(LogUWObjects, Verbose, TEXT("Counter %s: Target reached! (%d)"),
		*GetName(), TargetCount);
}

void AUWCounter::Reset()
{
	Super::Reset();

	if (bCountDown)
	{
		CurrentCount = TargetCount;
	}
	else
	{
		CurrentCount = 0;
	}

	OnCountChanged.Broadcast(this, CurrentCount);
}

void AUWCounter::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	if (SignalName == FName(TEXT("Increment")))
	{
		Increment();
	}
	else if (SignalName == FName(TEXT("Decrement")))
	{
		Decrement();
	}
	else if (SignalName == FName(TEXT("Reset")))
	{
		Reset();
	}
	else if (SignalName == FName(TEXT("SetCount")))
	{
		SetCount(FMath::RoundToInt32(Payload.Value));
	}
	else
	{
		// Default behavior for unrecognized signals (e.g. "Switched", "Activated"):
		// use bBoolValue to increment (true) or decrement (false)
		if (Payload.bBoolValue)
		{
			Increment();
		}
		else
		{
			Decrement();
		}
	}
}
