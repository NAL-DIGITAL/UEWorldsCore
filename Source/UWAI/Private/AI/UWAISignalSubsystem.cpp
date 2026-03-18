// Copyright NALWorlds Team. All Rights Reserved.

#include "AI/UWAISignalSubsystem.h"

void UUWAISignalSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

bool UUWAISignalSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UUWAISignalSubsystem::BroadcastSignal(const FUWAISignal& Signal)
{
	const float RadiusSq = Signal.Radius * Signal.Radius;
	const bool bHasRadius = Signal.Radius > 0.0f;

	for (const FSignalListener& Listener : Listeners)
	{
		// Don't send to self
		if (Listener.NPCHandle == Signal.Sender)
		{
			continue;
		}

		// Check signal type match
		if (Listener.SignalTypes.Num() > 0 && !Listener.SignalTypes.HasTag(Signal.SignalType))
		{
			continue;
		}

		// Spatial filtering
		if (bHasRadius && Listener.OwnerActor.IsValid())
		{
			const float DistSq = FVector::DistSquared(Signal.Location, Listener.OwnerActor->GetActorLocation());
			if (DistSq > RadiusSq)
			{
				continue;
			}
		}

		// Deliver
		Listener.Callback.ExecuteIfBound(Signal);
	}

	// Fire Blueprint event
	OnAISignalBroadcast.Broadcast(Signal);
}

void UUWAISignalSubsystem::RegisterListener(
	const FUWNPCHandle& NPCHandle,
	const FGameplayTagContainer& SignalTypes,
	AActor* OwnerActor,
	const FUWAISignalCallback& Callback)
{
	FSignalListener& NewListener = Listeners.AddDefaulted_GetRef();
	NewListener.NPCHandle = NPCHandle;
	NewListener.SignalTypes = SignalTypes;
	NewListener.Callback = Callback;
	NewListener.OwnerActor = OwnerActor;
}

void UUWAISignalSubsystem::UnregisterListener(const FUWNPCHandle& NPCHandle)
{
	Listeners.RemoveAll([&NPCHandle](const FSignalListener& Listener)
	{
		return Listener.NPCHandle == NPCHandle;
	});
}
