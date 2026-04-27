// Copyright NALWorlds Team. All Rights Reserved.

#include "Core/UWGameplayMessageSubsystem.h"

UUWGameplayMessageSubsystem* UUWGameplayMessageSubsystem::Get(const UObject* WorldContextObject)
{
	if (!WorldContextObject)
	{
		return nullptr;
	}

	const UWorld* World = WorldContextObject->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	UGameInstance* GI = World->GetGameInstance();
	if (!GI)
	{
		return nullptr;
	}

	return GI->GetSubsystem<UUWGameplayMessageSubsystem>();
}

void UUWGameplayMessageSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UUWGameplayMessageSubsystem::Deinitialize()
{
	ChannelListeners.Empty();
	ListenerIdToChannel.Empty();
	Super::Deinitialize();
}

void UUWGameplayMessageSubsystem::BroadcastMessage(FGameplayTag Channel, const FUWGameplayMessage& Message)
{
	if (!Channel.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWGameplayMessageSubsystem::BroadcastMessage called with invalid channel"));
		return;
	}

	// Re-entrant guard: allow nested broadcasts but defer removals
	const bool bWasAlreadyBroadcasting = bIsBroadcasting;
	bIsBroadcasting = true;

	// Notify listeners on EXACT channel match and PARENT channels.
	// Broadcasting on UW.Combat.Kill.Headshot should reach listeners on:
	//   UW.Combat.Kill.Headshot (exact), UW.Combat.Kill, UW.Combat, UW
	//
	// We iterate only over channel buckets that exist in our map and match
	// the broadcast channel via MatchesTag, rather than iterating ALL listeners.
	for (auto& Pair : ChannelListeners)
	{
		const FGameplayTag& ListenerChannel = Pair.Key;

		// Channel.MatchesTag(ListenerChannel) is true when ListenerChannel equals Channel
		// or is a parent of Channel. This is the hierarchical matching we want:
		//   Broadcast "UW.Combat.Kill.Headshot".MatchesTag("UW.Combat") == true
		//   Broadcast "UW.Combat.Kill.Headshot".MatchesTag("UW.Combat.Kill") == true
		//   Broadcast "UW.Combat.Kill.Headshot".MatchesTag("UW.Combat.Kill.Headshot") == true
		//   Broadcast "UW.Combat.Kill.Headshot".MatchesTag("UW.Movement") == false
		if (!Channel.MatchesTag(ListenerChannel))
		{
			continue;
		}

		for (const FListenerEntry& Entry : Pair.Value)
		{
			if (Entry.Callback)
			{
				Entry.Callback(Channel, Message);
			}
		}
	}

	bIsBroadcasting = bWasAlreadyBroadcasting;

	// Process deferred additions and removals after outermost broadcast completes
	if (!bIsBroadcasting)
	{
		if (PendingAdds.Num() > 0)
		{
			ProcessPendingAdds();
		}
		if (PendingRemovals.Num() > 0)
		{
			ProcessPendingRemovals();
		}
	}
}

FUWMessageListenerHandle UUWGameplayMessageSubsystem::ListenForMessage(
	FGameplayTag Channel, FUWMessageListenerDelegate Callback)
{
	if (!Channel.IsValid())
	{
		return FUWMessageListenerHandle();
	}

	// Wrap the dynamic delegate in a TFunction
	// Prevent the delegate from being garbage collected by preventing the bound object from going away
	TWeakObjectPtr<UObject> WeakBound;
	if (Callback.IsBound())
	{
		WeakBound = Callback.GetUObject();
	}

	auto Lambda = [Callback](FGameplayTag Ch, const FUWGameplayMessage& Msg)
	{
		if (Callback.IsBound())
		{
			const_cast<FUWMessageListenerDelegate&>(Callback).Execute(Ch, Msg);
		}
	};

	const int32 Id = NextListenerId++;
	FListenerEntry Entry;
	Entry.Id = Id;
	Entry.Channel = Channel;
	Entry.Callback = MoveTemp(Lambda);
	Entry.BoundObject = WeakBound;

	if (bIsBroadcasting)
	{
		// Defer addition until after broadcast completes to avoid modifying
		// ChannelListeners while iterating over it
		PendingAdds.Add(MoveTemp(Entry));
	}
	else
	{
		ChannelListeners.FindOrAdd(Channel).Add(MoveTemp(Entry));
	}
	ListenerIdToChannel.Add(Id, Channel);

	return FUWMessageListenerHandle(Id);
}

FUWMessageListenerHandle UUWGameplayMessageSubsystem::ListenForMessage(
	FGameplayTag Channel, TFunction<void(FGameplayTag, const FUWGameplayMessage&)> Callback)
{
	if (!Channel.IsValid() || !Callback)
	{
		return FUWMessageListenerHandle();
	}

	const int32 Id = NextListenerId++;
	FListenerEntry Entry;
	Entry.Id = Id;
	Entry.Channel = Channel;
	Entry.Callback = MoveTemp(Callback);

	if (bIsBroadcasting)
	{
		// Defer addition until after broadcast completes
		PendingAdds.Add(MoveTemp(Entry));
	}
	else
	{
		ChannelListeners.FindOrAdd(Channel).Add(MoveTemp(Entry));
	}
	ListenerIdToChannel.Add(Id, Channel);

	return FUWMessageListenerHandle(Id);
}

void UUWGameplayMessageSubsystem::StopListening(FUWMessageListenerHandle Handle)
{
	if (!Handle.IsValid())
	{
		return;
	}

	if (bIsBroadcasting)
	{
		// Defer removal until broadcast finishes
		PendingRemovals.Add(Handle.Id);
	}
	else
	{
		// Use the index to find which channel bucket this listener is in
		if (const FGameplayTag* ChannelPtr = ListenerIdToChannel.Find(Handle.Id))
		{
			if (TArray<FListenerEntry>* Bucket = ChannelListeners.Find(*ChannelPtr))
			{
				Bucket->RemoveAll([&Handle](const FListenerEntry& E) { return E.Id == Handle.Id; });
				if (Bucket->Num() == 0)
				{
					ChannelListeners.Remove(*ChannelPtr);
				}
			}
			ListenerIdToChannel.Remove(Handle.Id);
		}
	}
}

void UUWGameplayMessageSubsystem::StopListeningForObject(const UObject* Object)
{
	if (!Object)
	{
		return;
	}

	if (bIsBroadcasting)
	{
		// Collect IDs of all listeners bound to this object for deferred removal
		for (auto& Pair : ChannelListeners)
		{
			for (const FListenerEntry& Entry : Pair.Value)
			{
				if (Entry.BoundObject.Get() == Object)
				{
					PendingRemovals.Add(Entry.Id);
				}
			}
		}
	}
	else
	{
		// Remove directly from all channel buckets
		TArray<FGameplayTag> EmptyChannels;
		for (auto& Pair : ChannelListeners)
		{
			Pair.Value.RemoveAll([Object, this](const FListenerEntry& E)
			{
				if (E.BoundObject.Get() == Object)
				{
					ListenerIdToChannel.Remove(E.Id);
					return true;
				}
				return false;
			});
			if (Pair.Value.Num() == 0)
			{
				EmptyChannels.Add(Pair.Key);
			}
		}
		for (const FGameplayTag& Tag : EmptyChannels)
		{
			ChannelListeners.Remove(Tag);
		}
	}
}

TArray<FGameplayTag> UUWGameplayMessageSubsystem::GetActiveChannels() const
{
	TArray<FGameplayTag> Result;
	ChannelListeners.GetKeys(Result);
	return Result;
}

bool UUWGameplayMessageSubsystem::HasListeners(FGameplayTag Channel) const
{
	// Check if any channel bucket matches (exact or parent)
	for (const auto& Pair : ChannelListeners)
	{
		if (Pair.Key == Channel || Channel.MatchesTag(Pair.Key))
		{
			if (Pair.Value.Num() > 0)
			{
				return true;
			}
		}
	}
	return false;
}

void UUWGameplayMessageSubsystem::ProcessPendingAdds()
{
	for (FListenerEntry& Entry : PendingAdds)
	{
		ChannelListeners.FindOrAdd(Entry.Channel).Add(MoveTemp(Entry));
	}
	PendingAdds.Empty();
}

void UUWGameplayMessageSubsystem::ProcessPendingRemovals()
{
	for (const int32 RemoveId : PendingRemovals)
	{
		if (const FGameplayTag* ChannelPtr = ListenerIdToChannel.Find(RemoveId))
		{
			if (TArray<FListenerEntry>* Bucket = ChannelListeners.Find(*ChannelPtr))
			{
				Bucket->RemoveAll([RemoveId](const FListenerEntry& E) { return E.Id == RemoveId; });
				if (Bucket->Num() == 0)
				{
					ChannelListeners.Remove(*ChannelPtr);
				}
			}
			ListenerIdToChannel.Remove(RemoveId);
		}
	}
	PendingRemovals.Empty();
}
