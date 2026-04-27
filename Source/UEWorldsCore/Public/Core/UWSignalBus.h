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
 *
 * Performance: Broadcast walks UP the broadcast tag's parent hierarchy and does O(1)
 * TMap lookups at each level. Complexity is O(depth * S) where depth is typically 3-4,
 * instead of O(K * S) where K is the number of unique subscription tags.
 *
 * Shares cycle-detection state (UWSignal::GetDepth() / GetVisitedSet()) with
 * UWPrimitive::SendSignal so mixed bus/direct chains cannot stack-overflow.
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
	 *  A subscriber on "UW.Signal.Zone" receives broadcasts on "UW.Signal.Zone.RoomA".
	 *  Respects UWSignal::GetDepth() / GetVisitedSet() cycle detection (shared with SendSignal).
	 *
	 *  Algorithm: walks up the broadcast tag's parent hierarchy (O(depth) lookups)
	 *  instead of iterating all subscription keys (O(K) comparisons). */
	UFUNCTION(BlueprintCallable, Category = "UW Signal Bus")
	void Broadcast(FGameplayTag ChannelTag, const FUWSignalPayload& Payload);

	/** Get number of subscribers on a channel (exact match, excludes stale weak ptrs). */
	int32 GetSubscriberCount(FGameplayTag ChannelTag) const;

private:
	/** Channel -> subscribers mapping.
	 *  TMap with TArray value for O(1) channel lookup instead of O(N) iteration.
	 *  Hierarchical matching is handled at broadcast time by walking parent tags. */
	TMap<FGameplayTag, TArray<TWeakObjectPtr<AUWPrimitive>>> Subscriptions;

	/** Collect subscribers for a broadcast tag by walking up the parent hierarchy.
	 *  For tag UW.Signal.Zone.RoomA, checks: UW.Signal.Zone.RoomA, UW.Signal.Zone,
	 *  UW.Signal, UW — doing O(1) TMap lookups at each level. */
	void CollectMatchingSubscribers(FGameplayTag BroadcastTag, TArray<TWeakObjectPtr<AUWPrimitive>>& OutTargets) const;
};
