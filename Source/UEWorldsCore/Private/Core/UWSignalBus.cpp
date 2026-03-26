// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWSignalBus.h"
#include "Core/UWSignalDepth.h"
#include "Primitives/UWPrimitive.h"
#include "UEWorldsCore.h"

void UUWSignalBus::Subscribe(AUWPrimitive* Listener, FGameplayTag ChannelTag)
{
	if (!Listener || !ChannelTag.IsValid())
	{
		return;
	}

	TArray<TWeakObjectPtr<AUWPrimitive>>& Listeners = Subscriptions.FindOrAdd(ChannelTag);
	Listeners.AddUnique(Listener);
}

void UUWSignalBus::Unsubscribe(AUWPrimitive* Listener, FGameplayTag ChannelTag)
{
	if (!Listener || !ChannelTag.IsValid())
	{
		return;
	}

	if (TArray<TWeakObjectPtr<AUWPrimitive>>* Listeners = Subscriptions.Find(ChannelTag))
	{
		Listeners->Remove(Listener);
		if (Listeners->IsEmpty())
		{
			Subscriptions.Remove(ChannelTag);
		}
	}
}

void UUWSignalBus::UnsubscribeAll(AUWPrimitive* Listener)
{
	if (!Listener)
	{
		return;
	}

	// Iterate all channels and remove this listener from each
	for (auto It = Subscriptions.CreateIterator(); It; ++It)
	{
		It->Value.Remove(Listener);
		if (It->Value.IsEmpty())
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

	// --- Cycle detection (shared with UWPrimitive::SendSignal) ---
	if (UWSignal::GDepth >= UWSignal::MaxDepth)
	{
		UE_LOG(LogUEWorldsCore, Warning,
			TEXT("SignalBus::Broadcast depth limit reached (%d) on channel [%s]. Breaking loop."),
			UWSignal::GDepth, *ChannelTag.ToString());
		return;
	}

	// Track whether we're the outermost frame so we can clean up GVisitedSet
	const bool bIsOutermostFrame = (UWSignal::GDepth == 0);
	UWSignal::GDepth++;

	// --- Collect matching subscribers via hierarchical tag walk ---
	// Strategy: iterate only subscription keys, check if the broadcast channel
	// matches each key (ChannelTag.MatchesTag(SubscriptionKey) means ChannelTag
	// equals or is a child of SubscriptionKey).  Because we now store
	// TMap<Tag, Array>, the inner loop per channel is O(1) lookup + array scan.
	// The outer loop is over unique subscription tags, not individual subscribers.
	TArray<TWeakObjectPtr<AUWPrimitive>> Targets;

	for (auto& Pair : Subscriptions)
	{
		// ChannelTag.MatchesTag(Pair.Key) is true when Pair.Key is an ancestor
		// or exact match of ChannelTag.
		// Example: broadcast "UW.Signal.Zone.RoomA", subscriber on "UW.Signal.Zone" matches.
		if (ChannelTag.MatchesTag(Pair.Key))
		{
			for (const TWeakObjectPtr<AUWPrimitive>& Weak : Pair.Value)
			{
				if (Weak.IsValid())
				{
					Targets.AddUnique(Weak);
				}
			}
		}
	}

	// --- Deliver signal to matched listeners ---
	for (const TWeakObjectPtr<AUWPrimitive>& WeakTarget : Targets)
	{
		AUWPrimitive* Target = WeakTarget.Get();
		if (!Target)
		{
			continue;
		}

		// Per-actor visited check: prevent the same actor from receiving the
		// same signal chain more than once (mirrors UWPrimitive::SendSignal logic)
		if (UWSignal::GVisitedSet.Contains(Target))
		{
			continue;
		}

		// Re-check depth in case a ReceiveSignal cascaded and consumed budget
		if (UWSignal::GDepth >= UWSignal::MaxDepth)
		{
			UE_LOG(LogUEWorldsCore, Warning,
				TEXT("SignalBus::Broadcast depth limit reached mid-delivery (%d) on channel [%s]. Stopping."),
				UWSignal::GDepth, *ChannelTag.ToString());
			break;
		}

		Target->ReceiveSignal(nullptr, Payload.SignalName, Payload);
	}

	// --- Unwind ---
	UWSignal::GDepth--;
	if (bIsOutermostFrame && UWSignal::GDepth == 0)
	{
		UWSignal::GVisitedSet.Reset();
	}
}

int32 UUWSignalBus::GetSubscriberCount(FGameplayTag ChannelTag) const
{
	const TArray<TWeakObjectPtr<AUWPrimitive>>* Listeners = Subscriptions.Find(ChannelTag);
	if (!Listeners)
	{
		return 0;
	}

	int32 Count = 0;
	for (const TWeakObjectPtr<AUWPrimitive>& Weak : *Listeners)
	{
		if (Weak.IsValid())
		{
			++Count;
		}
	}
	return Count;
}
