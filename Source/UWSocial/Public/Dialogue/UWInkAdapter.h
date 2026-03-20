// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Inkpot/InkpotValue.h"
#include "UWInkAdapter.generated.h"

class UInkpotStory;

/**
 * UUWInkAdapter - Bridges Ink narrative scripts to UW game systems.
 *
 * Registers external functions with an Inkpot story so that Ink scripts
 * can query and modify game state directly:
 *
 * Available Ink external functions after BindToStory():
 *   broadcast_signal(target_id, signal_name)  → Sends signal to primitive by ID
 *   has_item(item_id)                         → Returns true if player has item
 *   get_metric(metric_name)                   → Returns character metric value (e.g. "Health")
 *   set_quest_state(quest_id, state)          → Accepts/completes/fails quest by ID
 *   broadcast_channel(channel_tag)            → Broadcasts on a signal bus channel
 *
 * Usage:
 *   auto* Adapter = NewObject<UUWInkAdapter>();
 *   Adapter->BindToStory(Story, PlayerActor);
 */
UCLASS(BlueprintType)
class UWSOCIAL_API UUWInkAdapter : public UObject
{
	GENERATED_BODY()

public:
	/** Register all UW external functions with an Ink story.
	 *  @param Story   The Inkpot story to bind to.
	 *  @param Context The actor providing game context (usually the player). */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue|Ink")
	void BindToStory(UInkpotStory* Story, AActor* ContextActor);

	/** Unbind all UW external functions from the current story. */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue|Ink")
	void UnbindFromStory();

	/** Get the bound story */
	UFUNCTION(BlueprintPure, Category = "UW Dialogue|Ink")
	UInkpotStory* GetBoundStory() const { return BoundStory.Get(); }

private:
	UPROPERTY()
	TWeakObjectPtr<UInkpotStory> BoundStory;

	UPROPERTY()
	TWeakObjectPtr<AActor> ContextActor;

	// --- Ink external function implementations ---
	// Each must be UFUNCTION() for dynamic delegate binding.

	/** broadcast_signal(target_id, signal_name) → bool success */
	UFUNCTION()
	FInkpotValue Ink_BroadcastSignal(const TArray<FInkpotValue>& Values);

	/** has_item(item_id) → bool */
	UFUNCTION()
	FInkpotValue Ink_HasItem(const TArray<FInkpotValue>& Values);

	/** get_metric(metric_name) → float */
	UFUNCTION()
	FInkpotValue Ink_GetMetric(const TArray<FInkpotValue>& Values);

	/** set_quest_state(quest_id, state_name) → bool success */
	UFUNCTION()
	FInkpotValue Ink_SetQuestState(const TArray<FInkpotValue>& Values);

	/** broadcast_channel(channel_tag) → void (returns true) */
	UFUNCTION()
	FInkpotValue Ink_BroadcastChannel(const TArray<FInkpotValue>& Values);
};
