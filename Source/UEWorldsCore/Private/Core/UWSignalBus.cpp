// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWSignalBus.h"
#include "Primitives/UWPrimitive.h"

void UUWSignalBus::Subscribe(AUWPrimitive* Listener, FGameplayTag ChannelTag)
{
	if (!Listener || !ChannelTag.IsValid())
	{
		return;
	}

	Subscriptions.Add(ChannelTag, Listener);
}

void UUWSignalBus::Unsubscribe(AUWPrimitive* Listener, FGameplayTag ChannelTag)
{
	if (!Listener || !ChannelTag.IsValid())
	{
		return;
	}

	Subscriptions.RemoveSingle(ChannelTag, Listener);
}

void UUWSignalBus::UnsubscribeAll(AUWPrimitive* Listener)
{
	if (!Listener)
	{
		return;
	}

	// Remove all entries where this listener is the value
	for (auto It = Subscriptions.CreateIterator(); It; ++It)
	{
		if (It->Value == Listener)
		{
			It.RemoveCurrent();
		}
	}
}

void UUWSignalBus::Broadcast(FGameplayTag ChannelTag, const FUWSignalPayload& Payload)
{
	if (!ChannelTag.IsValid())
	{
		return;
	}

	// Collect matching subscribers: any subscription whose tag matches the broadcast channel
	// (hierarchical — subscriber on parent tag receives child broadcasts)
	TArray<TWeakObjectPtr<AUWPrimitive>> Targets;

	for (auto& Pair : Subscriptions)
	{
		// A subscriber on "UW.Signal.Zone" should receive "UW.Signal.Zone.RoomA"
		// ChannelTag.MatchesTag checks if ChannelTag has SubscriptionTag as parent
		if (ChannelTag.MatchesTag(Pair.Key))
		{
			if (Pair.Value.IsValid())
			{
				Targets.AddUnique(Pair.Value);
			}
		}
	}

	// Deliver signal to all matched listeners
	for (const TWeakObjectPtr<AUWPrimitive>& WeakTarget : Targets)
	{
		if (AUWPrimitive* Target = WeakTarget.Get())
		{
			Target->ReceiveSignal(nullptr, Payload.SignalName, Payload);
		}
	}
}

int32 UUWSignalBus::GetSubscriberCount(FGameplayTag ChannelTag) const
{
	int32 Count = 0;
	for (auto It = Subscriptions.CreateConstKeyIterator(ChannelTag); It; ++It)
	{
		if (It->Value.IsValid())
		{
			++Count;
		}
	}
	return Count;
}
