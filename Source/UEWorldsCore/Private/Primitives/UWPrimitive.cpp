// Copyright NALWorlds Team. All Rights Reserved.

#include "Primitives/UWPrimitive.h"
#include "Core/UWSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "UEWorldsCore.h"

// Game-thread-only signal cycle detection (not thread_local — UE game thread only)
static TSet<const AUWPrimitive*> GSignalVisitedSet;
static int32 GSignalDepth = 0;

AUWPrimitive::AUWPrimitive()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	CurrentState = EUWPrimitiveState::Inactive;
}

void AUWPrimitive::BeginPlay()
{
	Super::BeginPlay();

	// Register with subsystem
	if (UUWSubsystem* Subsystem = GetSubsystem())
	{
		Subsystem->RegisterPrimitive(this);
	}
}

void AUWPrimitive::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Unregister from subsystem
	if (UUWSubsystem* Subsystem = GetSubsystem())
	{
		Subsystem->UnregisterPrimitive(this);
	}

	Super::EndPlay(EndPlayReason);
}

void AUWPrimitive::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPrimitive, CurrentState);
}

void AUWPrimitive::Activate()
{
	if (CurrentState == EUWPrimitiveState::Disabled)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Cannot activate disabled primitive: %s"), *GetName());
		return;
	}

	if (CurrentState == EUWPrimitiveState::Active)
	{
		return;
	}

	CurrentState = EUWPrimitiveState::Active;
	OnStateChanged.Broadcast(this, CurrentState);
	K2_OnActivated();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive activated: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::Deactivate()
{
	if (CurrentState == EUWPrimitiveState::Disabled)
	{
		return;
	}

	if (CurrentState == EUWPrimitiveState::Inactive)
	{
		return;
	}

	CurrentState = EUWPrimitiveState::Inactive;
	OnStateChanged.Broadcast(this, CurrentState);
	K2_OnDeactivated();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive deactivated: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::Reset()
{
	CurrentState = EUWPrimitiveState::Inactive;
	OnStateChanged.Broadcast(this, CurrentState);
	K2_OnPrimitiveReset();

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive reset: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::Disable()
{
	CurrentState = EUWPrimitiveState::Disabled;
	OnStateChanged.Broadcast(this, CurrentState);

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive disabled: %s"), *PrimitiveID.ToString());
}

void AUWPrimitive::SendSignal(FName SignalName, const FUWSignalPayload& Payload)
{
	if (GSignalVisitedSet.Contains(this) || GSignalDepth >= MaxSignalDepth)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("Signal cycle detected on %s (depth %d). Breaking loop."),
			*PrimitiveID.ToString(), GSignalDepth);
		return;
	}

	GSignalVisitedSet.Add(this);
	GSignalDepth++;

	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive %s sending signal: %s"), *PrimitiveID.ToString(), *SignalName.ToString());

	for (const TSoftObjectPtr<AUWPrimitive>& SoftPrimitive : ConnectedPrimitives)
	{
		if (AUWPrimitive* ConnectedPrimitive = SoftPrimitive.Get())
		{
			ConnectedPrimitive->ReceiveSignal(this, SignalName, Payload);
		}
	}

	GSignalDepth--;
	if (GSignalDepth == 0)
	{
		GSignalVisitedSet.Reset();
	}
}

void AUWPrimitive::ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload)
{
	UE_LOG(LogUEWorldsCore, Verbose, TEXT("Primitive %s received signal %s from %s"),
		*PrimitiveID.ToString(),
		*SignalName.ToString(),
		Sender ? *Sender->PrimitiveID.ToString() : TEXT("NULL"));

	OnSignalReceived.Broadcast(Sender, SignalName, Payload);
	K2_OnSignalReceived(Sender, SignalName, Payload);
}

void AUWPrimitive::OnRep_CurrentState()
{
	OnStateChanged.Broadcast(this, CurrentState);
}

UUWSubsystem* AUWPrimitive::GetSubsystem()
{
	if (!CachedSubsystem)
	{
		CachedSubsystem = UUWSubsystem::Get(this);
	}
	return CachedSubsystem;
}
