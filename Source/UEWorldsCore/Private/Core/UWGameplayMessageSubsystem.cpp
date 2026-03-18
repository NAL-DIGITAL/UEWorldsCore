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
	Listeners.Empty();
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

	// Notify all listeners whose channel matches or is a parent of the broadcast channel
	for (const FListenerEntry& Entry : Listeners)
	{
		if (!Entry.Callback)
		{
			continue;
		}

		// Match: listener on UW.Message.Kill receives broadcast on UW.Message.Kill.Headshot
		if (Channel.MatchesTag(Entry.Channel))
		{
			Entry.Callback(Channel, Message);
		}
	}

	bIsBroadcasting = bWasAlreadyBroadcasting;

	// Process deferred removals after outermost broadcast completes
	if (!bIsBroadcasting && PendingRemovals.Num() > 0)
	{
		for (const int32 RemoveId : PendingRemovals)
		{
			Listeners.RemoveAll([RemoveId](const FListenerEntry& E) { return E.Id == RemoveId; });
		}
		PendingRemovals.Empty();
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
	Listeners.Add(MoveTemp(Entry));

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
	Listeners.Add(MoveTemp(Entry));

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
		Listeners.RemoveAll([&Handle](const FListenerEntry& E) { return E.Id == Handle.Id; });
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
		for (const FListenerEntry& Entry : Listeners)
		{
			if (Entry.BoundObject.Get() == Object)
			{
				PendingRemovals.Add(Entry.Id);
			}
		}
	}
	else
	{
		Listeners.RemoveAll([Object](const FListenerEntry& E)
		{
			return E.BoundObject.Get() == Object;
		});
	}
}

TArray<FGameplayTag> UUWGameplayMessageSubsystem::GetActiveChannels() const
{
	TSet<FGameplayTag> Channels;
	for (const FListenerEntry& Entry : Listeners)
	{
		Channels.Add(Entry.Channel);
	}
	return Channels.Array();
}

bool UUWGameplayMessageSubsystem::HasListeners(FGameplayTag Channel) const
{
	for (const FListenerEntry& Entry : Listeners)
	{
		if (Entry.Channel == Channel || Channel.MatchesTag(Entry.Channel))
		{
			return true;
		}
	}
	return false;
}
