// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWSignalBus.generated.h"

class AUWPrimitive;
struct FUWSignalPayload;

/**
 * UUWSignalBus — tag-based signal routing subsystem.
 * Enables broadcast-style signal delivery: "all doors tagged UW.Signal.Zone.RoomA, close."
 * Complements direct wiring (ConnectedPrimitives) with implicit tag channels.
 * Uses hierarchical GameplayTag matching — subscribing to UW.Signal.Zone
 * receives broadcasts on UW.Signal.Zone.RoomA.
 */
UCLASS()
class UEWORLDSCORE_API UUWSignalBus : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Subscribe a primitive to signals on a channel tag. */
	void Subscribe(AUWPrimitive* Listener, FGameplayTag ChannelTag);

	/** Unsubscribe a primitive from a channel. */
	void Unsubscribe(AUWPrimitive* Listener, FGameplayTag ChannelTag);

	/** Unsubscribe a primitive from all channels. */
	void UnsubscribeAll(AUWPrimitive* Listener);

	/** Broadcast a signal to all subscribers matching the channel (hierarchical match).
	 *  A subscriber on "UW.Signal.Zone" receives broadcasts on "UW.Signal.Zone.RoomA". */
	UFUNCTION(BlueprintCallable, Category = "UW Signal Bus")
	void Broadcast(FGameplayTag ChannelTag, const FUWSignalPayload& Payload);

	/** Get number of subscribers on a channel (exact match). */
	int32 GetSubscriberCount(FGameplayTag ChannelTag) const;

private:
	/** Channel -> subscribers mapping */
	TMultiMap<FGameplayTag, TWeakObjectPtr<AUWPrimitive>> Subscriptions;
};
