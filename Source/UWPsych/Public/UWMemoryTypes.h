// Copyright NALWorlds Team. All Rights Reserved.
//
// FUWMemoryRecord — a single episodic memory entry stored by UUWMemoryComponent.
// See docs/architecture/universal-simulation-architecture.md (Sprint 2 — Memory)
// and project brief: NPCs forget events the moment they happen; this struct
// closes the loop by giving each agent a weighted ring buffer of past events
// that decays over time, with emotionally-charged entries sticking around longer.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWMemoryTypes.generated.h"

/**
 * One recorded episode in an NPC's memory.
 *
 *  - Timestamp / Location: when and where it happened.
 *  - EventTag             : what happened (UW.Event.* — Damage, Death, GiftGiven, ...).
 *  - Instigator / Target  : weak refs (the actor may die or be GC'd before recall).
 *  - InstigatorName /
 *    TargetName           : persistent FName captured at insertion time so we can
 *                           still answer "do you remember that Bandit_3 killed you?"
 *                           after Bandit_3 is destroyed.
 *  - EmotionalValence     : -1 (very bad for me) to +1 (very good). Drives both
 *                           the recall sort key and the decay-resistance curve.
 *  - Weight               : 0..1, drops over time via UUWMemoryComponent::DecayStep.
 *                           At <= 0 the record is erased on the next decay tick.
 *  - ContextTags          : extra payload tags for richer recall queries
 *                           (e.g., scene tags, payload tags from the originating
 *                           FUWReactionMessage).
 */
USTRUCT(BlueprintType)
struct UWPSYCH_API FUWMemoryRecord
{
	GENERATED_BODY()

	/** Game-time timestamp (seconds since world start). */
	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	double Timestamp = 0.0;

	/** Event type — UW.Event.Death, UW.Event.GiftGiven, UW.Event.KindActPerformed, etc. */
	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	FGameplayTag EventTag;

	/** Who caused the event (e.g., the killer in a murder). Weak — may die. */
	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	TWeakObjectPtr<AActor> Instigator;

	/** Persistent name of instigator (for queries after Instigator destroyed). */
	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	FName InstigatorName;

	/** Target of the event (e.g., the victim). Weak. */
	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	TWeakObjectPtr<AActor> Target;

	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	FName TargetName;

	/** Where it happened. */
	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	FVector Location = FVector::ZeroVector;

	/** -1 (very negative for me) to +1 (very positive for me). Drives recall priority. */
	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	float EmotionalValence = 0.0f;

	/** Current memory weight 0..1 (decays over time). At 0 the record can be evicted. */
	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	float Weight = 1.0f;

	/** Optional payload tags for richer queries. */
	UPROPERTY(BlueprintReadOnly, Category = "Memory")
	FGameplayTagContainer ContextTags;
};
