// Copyright NALWorlds Team. All Rights Reserved.

#include "TimeRewind/UWTimeRewindPrimitive.h"
#include "TimeRewind/UWTimeRewindSubsystem.h"
#include "UWGameplay.h"
#include "Engine/World.h"

AUWTimeRewindPrimitive::AUWTimeRewindPrimitive()
{
	PrimaryActorTick.bCanEverTick = true;
}

void AUWTimeRewindPrimitive::BeginPlay()
{
	Super::BeginPlay();
	bArmed = bStartArmed;
	CooldownRemaining = 0.0f;

	if (UUWTimeRewindSubsystem* Sub = UUWTimeRewindSubsystem::Get(GetWorld()))
	{
		Sub->OnWorldRewindEnded.AddDynamic(this, &AUWTimeRewindPrimitive::HandleWorldRewindEnded);
	}
}

void AUWTimeRewindPrimitive::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (CooldownRemaining > 0.0f)
	{
		CooldownRemaining = FMath::Max(0.0f, CooldownRemaining - DeltaTime);
	}
}

int32 AUWTimeRewindPrimitive::TriggerRewind()
{
	if (!bArmed || CooldownRemaining > 0.0f)
	{
		return 0;
	}
	UUWTimeRewindSubsystem* Sub = UUWTimeRewindSubsystem::Get(GetWorld());
	if (!Sub)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("UWTimeRewindPrimitive: no TimeRewindSubsystem available"));
		return 0;
	}

	const int32 Affected = Sub->StartWorldRewind(RewindDuration, GetActorLocation(), EffectRadius);
	CooldownRemaining = Cooldown;

	if (Affected > 0)
	{
		OnRewindTriggered.Broadcast(this, Affected);

		FUWSignalPayload Payload;
		Payload.SignalName = TEXT("OnRewindStarted");
		Payload.Value = static_cast<float>(Affected);
		Payload.Location = GetActorLocation();
		Payload.RelatedActor = this;
		SendSignal(TEXT("OnRewindStarted"), Payload);
	}

	return Affected;
}

void AUWTimeRewindPrimitive::CancelRewind()
{
	if (UUWTimeRewindSubsystem* Sub = UUWTimeRewindSubsystem::Get(GetWorld()))
	{
		Sub->StopAllRewinds();
	}
}

void AUWTimeRewindPrimitive::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	Super::ReceiveSignal(Sender, SignalName, Payload);

	const FName Lower = FName(*SignalName.ToString().ToLower());

	if (SignalName == TEXT("Trigger") || SignalName == TEXT("Activate") || SignalName == TEXT("Activated")
		|| Lower == TEXT("trigger") || Lower == TEXT("activate") || Lower == TEXT("activated"))
	{
		TriggerRewind();
	}
	else if (SignalName == TEXT("Stop") || SignalName == TEXT("Cancel")
		|| Lower == TEXT("stop") || Lower == TEXT("cancel"))
	{
		CancelRewind();
	}
	else if (SignalName == TEXT("Arm") || Lower == TEXT("arm"))
	{
		bArmed = true;
	}
	else if (SignalName == TEXT("Disarm") || Lower == TEXT("disarm"))
	{
		bArmed = false;
	}
}

void AUWTimeRewindPrimitive::HandleWorldRewindEnded()
{
	OnRewindEnded.Broadcast(this, 0);

	FUWSignalPayload Payload;
	Payload.SignalName = TEXT("OnRewindEnded");
	Payload.Location = GetActorLocation();
	Payload.RelatedActor = this;
	SendSignal(TEXT("OnRewindEnded"), Payload);
}
