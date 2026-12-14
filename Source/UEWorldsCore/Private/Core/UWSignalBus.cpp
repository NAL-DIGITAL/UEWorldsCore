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

		// Purge any stale weak pointers on this channel while we're here
		Listeners->RemoveAll([](const TWeakObjectPtr<AUWPrimitive>& Weak)
		{
			return !Weak.IsValid();
		});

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

void UUWSignalBus::CollectMatchingSubscribers(FGameplayTag BroadcastTag, TArray<TWeakObjectPtr<AUWPrimitive>>& OutTargets) const
{
	// Walk UP the broadcast tag's parent hierarchy, doing O(1) TMap lookups at each level.
	// For tag "UW.Signal.Zone.RoomA" this checks:
	//   1. UW.Signal.Zone.RoomA  (exact match)
	//   2. UW.Signal.Zone        (parent — subscribers here receive child broadcasts)
	//   3. UW.Signal              (grandparent)
	//   4. UW                     (root)
	// This is O(depth) lookups instead of O(K) MatchesTag() calls over all subscription keys.
	// Typical depth is 3-4 levels for UW.* tags.

	FGameplayTag CurrentTag = BroadcastTag;
	while (CurrentTag.IsValid())
	{
		if (const TArray<TWeakObjectPtr<AUWPrimitive>>* Listeners = Subscriptions.Find(CurrentTag))
		{
			for (const TWeakObjectPtr<AUWPrimitive>& Weak : *Listeners)
			{
				if (Weak.IsValid())
				{
					OutTargets.AddUnique(Weak);
				}
			}
		}

		// Walk up to parent tag. RequestDirectParent returns an invalid tag at the root.
		CurrentTag = CurrentTag.RequestDirectParent();
	}
}

void UUWSignalBus::Broadcast(FGameplayTag ChannelTag, const FUWSignalPayload& Payload)
{
	if (!ChannelTag.IsValid())
	{
		return;
	}

	// --- Cycle detection (shared with UWPrimitive::SendSignal) ---
	if (UWSignal::GetDepth() >= UWSignal::MaxDepth)
	{
		UE_LOG(LogUEWorldsCore, Warning,
			TEXT("SignalBus::Broadcast depth limit reached (%d) on channel [%s]. Breaking loop."),
			UWSignal::GetDepth(), *ChannelTag.ToString());
		return;
	}

	// RAII guard: increments depth, decrements + clears visited set on destruction.
	// Exception-safe — if any ReceiveSignal handler crashes, depth is always restored.
	const bool bIsOutermostFrame = (UWSignal::GetDepth() == 0);
	UWSignal::FDepthGuard DepthGuard;

	// --- Collect matching subscribers via parent-tag hierarchy walk ---
	// O(depth) TMap lookups instead of O(K) MatchesTag() calls over all subscription keys.
	TArray<TWeakObjectPtr<AUWPrimitive>> Targets;
	CollectMatchingSubscribers(ChannelTag, Targets);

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
		if (UWSignal::GetVisitedSet().Contains(Target))
		{
			continue;
		}

		// Re-check depth and total dispatch budget in case a ReceiveSignal cascaded
		if (UWSignal::GetDepth() >= UWSignal::MaxDepth)
		{
			UE_LOG(LogUEWorldsCore, Warning,
				TEXT("SignalBus::Broadcast depth limit reached mid-delivery (%d) on channel [%s]. Stopping."),
				UWSignal::GetDepth(), *ChannelTag.ToString());
			break;
		}
		if (UWSignal::GetDispatchCount() >= UWSignal::MaxDispatchesPerChain)
		{
			UE_LOG(LogUEWorldsCore, Warning,
				TEXT("SignalBus::Broadcast dispatch budget exhausted (%d/%d) on channel [%s]. Throttling fan-out."),
				UWSignal::GetDispatchCount(), UWSignal::MaxDispatchesPerChain, *ChannelTag.ToString());
			break;
		}

		UWSignal::GetDispatchCount()++;
		UWSignal::GetVisitedSet().Add(Target);
		Target->ReceiveSignal(nullptr, Payload.SignalName, Payload);
	}

	// --- Purge stale weak pointers on outermost frame ---
	if (bIsOutermostFrame)
	{
		for (auto It = Subscriptions.CreateIterator(); It; ++It)
		{
			It->Value.RemoveAll([](const TWeakObjectPtr<AUWPrimitive>& Weak)
			{
				return !Weak.IsValid();
			});
			if (It->Value.IsEmpty())
			{
				It.RemoveCurrent();
			}
		}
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
