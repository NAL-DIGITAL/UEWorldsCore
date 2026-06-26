// Copyright NALWorlds Team. All Rights Reserved.
//
// UWMemoryComponent — episodic memory for NPCs.
//
// Backed by a bounded ring buffer of FUWMemoryRecord. Memory weight decays on
// a slow timer (default every 30s) so the ticking cost is negligible. High
// |EmotionalValence| entries decay much slower than neutral ones, modelling
// the "flashbulb memory" effect — you remember the day a friend died for years,
// but not what you had for breakfast last Tuesday.
//
// Automatic event recording: BeginPlay subscribes to the root UW.Event tag on
// the GameplayMessageSubsystem with EGameplayMessageMatch::PartialMatch. Any
// FUWReactionMessage broadcast whose Target is this component's owner is
// auto-stored. Manual recording via RememberEvent() is also exposed for tests
// and Lua scripts.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameFramework/GameplayMessageSubsystem.h"
#include "UWMemoryTypes.h"
#include "UWMemoryComponent.generated.h"

struct FUWReactionMessage;

UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent, DisplayName = "UW Memory"))
class UWPSYCH_API UUWMemoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWMemoryComponent();

	/** Max memories retained. When full, lowest-weight entry is evicted on new add. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	int32 Capacity = 64;

	/** Weight decay per game-hour. High-emotion memories decay slower (see DecayMultiplierFor). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	float BaseDecayPerHour = 0.05f;

	/** Tick interval (sec) — how often decay runs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Memory")
	float DecayTickIntervalSec = 30.0f;

	/**
	 * Append a new memory.  If the buffer is at Capacity the lowest-weight
	 * existing record is evicted first.  EmotionalValence is clamped to [-1,+1]
	 * and Weight starts at 1.0.  Fires OnMemoryAdded.
	 */
	UFUNCTION(BlueprintCallable, Category = "Memory")
	void RememberEvent(FGameplayTag EventTag, AActor* Instigator, AActor* Target,
	                   const FVector& Location, float EmotionalValence,
	                   const FGameplayTagContainer& ContextTags);

	/**
	 * Has this NPC ever experienced an event with the given tag?
	 *
	 * @param EventTag        Required.  Matched via FGameplayTag::MatchesTag so
	 *                        passing a parent (UW.Event.Damage) catches children.
	 * @param InstigatorName  Optional filter.  If NAME_None the instigator is
	 *                        ignored.  Otherwise we accept a match against either
	 *                        InstigatorName or TargetName so callers can ask
	 *                        "do I remember X being involved in this kind of
	 *                        event at all?"
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Memory")
	bool Remembers(FGameplayTag EventTag, FName InstigatorName) const;

	/**
	 * Retrieve the N strongest memories matching the tag query.
	 *
	 * A record matches if either its EventTag matches any tag in QueryTags
	 * (via MatchesAny) or its ContextTags intersect QueryTags (via HasAny).
	 * Results are sorted descending by Weight * (1 + |EmotionalValence|) so
	 * vivid memories outrank fresh-but-neutral ones.
	 */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Memory")
	void Recall(FGameplayTagContainer QueryTags, int32 MaxResults,
	            TArray<FUWMemoryRecord>& OutMemories) const;

	/** Forcibly forget (e.g., amnesia event). Filtered by tag (MatchesTag). Returns the count removed. */
	UFUNCTION(BlueprintCallable, Category = "Memory")
	int32 Forget(FGameplayTag EventTag);

	/** Get current memory count. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Memory")
	int32 GetMemoryCount() const { return Memories.Num(); }

	/** Get all memories (debug/inspector). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Memory")
	const TArray<FUWMemoryRecord>& GetAllMemories() const { return Memories; }

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMemoryAdded, const FUWMemoryRecord&, Record);
	UPROPERTY(BlueprintAssignable, Category = "Memory")
	FOnMemoryAdded OnMemoryAdded;

	/**
	 * Explicit, deterministic decay advance for the seeded sim harness.
	 *
	 * Drives the SAME decay core as the self-tick timer but with a caller-supplied
	 * timestep, so a headless CreateWorld() run (where BeginPlay's timer never
	 * fires) can advance memory deterministically as a pure function of dt. No RNG,
	 * no wall-clock. Equivalent to the timer firing for DeltaSeconds of game time.
	 */
	UFUNCTION(BlueprintCallable, Category = "Memory")
	void AdvanceDecay(float DeltaSeconds) { DecayStepSeconds(DeltaSeconds); }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Timer entry point — decays for one DecayTickIntervalSec slice. */
	void DecayStep();

	/**
	 * Decay core: reduce every memory's weight for an arbitrary elapsed slice
	 * (DeltaSeconds → HoursElapsed). Pure function of DeltaSeconds + current
	 * weights; no RNG, no wall-clock. Shared by the timer path (DecayStep) and
	 * the harness path (AdvanceDecay).
	 */
	void DecayStepSeconds(float DeltaSeconds);

	/**
	 * Memory weight decay multiplier as a function of |EmotionalValence|.
	 * |V|=0 -> 1.0x (normal); |V|=1 -> 0.2x (very emotional = sticky).
	 */
	float DecayMultiplierFor(float Valence) const;

	/** When at capacity, evict the lowest-weight memory. */
	void EvictWeakest();

	/** UW.Event.* GameplayMessage listener — auto-records events targeting our owner. */
	void HandleEventMessage(FGameplayTag Channel, const FUWReactionMessage& Message);

private:
	UPROPERTY()
	TArray<FUWMemoryRecord> Memories;

	FTimerHandle DecayTimer;

	/** Handle for the UW.Event partial-match GameplayMessage listener. */
	FGameplayMessageListenerHandle EventListenerHandle;
};
