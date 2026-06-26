// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWInkSimulationBridge — registers Ink EXTERNAL functions that let .ink
// scripts query NPC simulation state (emotion, episodic memory, faction
// reputation, bio conditions) without leaking those modules into UWSocial's
// link layer.
//
// Inkpot binding pattern (see InkpotStory.h):
//   DECLARE_DYNAMIC_DELEGATE_RetVal_OneParam(FInkpotValue, FInkpotExternalFunction,
//                                            const TArray<FInkpotValue>&, Values);
//   Story->BindExternalFunction("emotion", FInkpotExternalFunction-bound-UFUNCTION, /*bLookAheadSafe=*/true);
//
// All Ink-callable handlers are read-only (lookahead-safe = true).
//
// Cross-module access uses runtime UClass reflection (FindObject<UClass>(...) +
// FindComponentByClass + UFunction::ProcessEvent) — the same pattern used by
// UWLuaState. This means UWSocial.Build.cs does NOT need to add UWPsych /
// UWBio / UWProgression as deps — components are resolved by /Script path at
// runtime, returning safe defaults if a target module isn't loaded.
//
// Ink example:
//   {emotion(self, "anger") > 50: "Get out of my tavern."|"What can I get you?"}
//   {remembers(self, "UW.Event.Murder", "player") > 0: "You. I remember you."}
//   {faction_rep("UW.Faction.Guards", "UW.Faction.Bandits") < -200: "Death to the bandits!"}
//   {has_condition(self, "UW.Condition.Drunk"): "*hic* whaa...?"}

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Inkpot/InkpotValue.h"
#include "UWInkSimulationBridge.generated.h"

class UInkpotStory;

/**
 * Spawnable component that binds simulation-query Ink EXTERNAL functions to a
 * UInkpotStory for the duration of a dialogue. Usually auto-created by
 * UUWInkAdapter::BindToStory, but can also be added to an NPC blueprint
 * by hand if a designer wants explicit control over the dialogue context.
 */
UCLASS(ClassGroup = "UW", meta = (BlueprintSpawnableComponent, DisplayName = "UW Ink Simulation Bridge"))
class UWSOCIAL_API UUWInkSimulationBridge : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWInkSimulationBridge();

	/**
	 * Register simulation EXTERNAL functions on the given Ink story.
	 *
	 * Bound functions (all read-only / lookahead-safe):
	 *   emotion(npc_id, axis)                       → float 0..100
	 *   remembers(npc_id, event_tag, instigator)    → bool
	 *   faction_rep(faction_a, faction_b)           → int32
	 *   has_condition(npc_id, condition_tag)        → bool
	 *   condition_severity(npc_id, condition_tag)   → float
	 *   dominant_emotion(npc_id)                    → string (UW.Emotion.* leaf)
	 *
	 * @param Story          Inkpot story to bind functions onto. Must be valid.
	 * @param DialogueOwner  Actor whose components we query when the Ink script
	 *                       passes "self" or "npc" as an NPC id. Usually the NPC
	 *                       speaking the dialogue.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue|Simulation")
	void RegisterOn(UInkpotStory* Story, AActor* DialogueOwner);

	/** Unbind all simulation functions from the previously-bound story. Safe to call multiple times. */
	UFUNCTION(BlueprintCallable, Category = "UW Dialogue|Simulation")
	void UnregisterFrom(UInkpotStory* Story);

protected:
	// ── Ink delegate entry points (must be UFUNCTIONs for dynamic binding) ─

	/** Ink: emotion(npc_id, axis) → float (0..100). Axis: "joy" "sadness" "anger" "fear" "trust" "disgust" "surprise" "anticipation". */
	UFUNCTION()
	FInkpotValue Ink_Emotion(const TArray<FInkpotValue>& Values);

	/** Ink: dominant_emotion(npc_id) → string (last segment of UW.Emotion.* tag). */
	UFUNCTION()
	FInkpotValue Ink_DominantEmotion(const TArray<FInkpotValue>& Values);

	/** Ink: remembers(npc_id, event_tag, instigator_name) → bool. */
	UFUNCTION()
	FInkpotValue Ink_Remembers(const TArray<FInkpotValue>& Values);

	/** Ink: faction_rep(faction_a, faction_b) → int32. */
	UFUNCTION()
	FInkpotValue Ink_FactionRep(const TArray<FInkpotValue>& Values);

	/** Ink: has_condition(npc_id, condition_tag) → bool. */
	UFUNCTION()
	FInkpotValue Ink_HasCondition(const TArray<FInkpotValue>& Values);

	/** Ink: condition_severity(npc_id, condition_tag) → float. */
	UFUNCTION()
	FInkpotValue Ink_ConditionSeverity(const TArray<FInkpotValue>& Values);

	// ── Internal query helpers (testable from C++) ─────────────────────────

	/** Read a Plutchik emotion value 0..100 for the resolved NPC. */
	float HandleEmotionQuery(const FString& NpcId, const FString& EmotionAxis) const;

	/** Return the leaf tag of the NPC's dominant Plutchik emotion, or empty string. */
	FString HandleDominantEmotionQuery(const FString& NpcId) const;

	/** Has the NPC ever remembered an event matching the tag (and optional instigator name)? */
	bool HandleRemembersQuery(const FString& NpcId, const FString& EventTagStr, const FString& InstigatorName) const;

	/** World faction matrix reputation between two faction tags. */
	int32 HandleFactionRepQuery(const FString& FactionA, const FString& FactionB) const;

	/** Does the NPC currently have a bio condition matching the tag? */
	bool HandleHasConditionQuery(const FString& NpcId, const FString& ConditionTagStr) const;

	/** Current severity of the matching condition (0 if absent). */
	float HandleConditionSeverityQuery(const FString& NpcId, const FString& ConditionTagStr) const;

	/**
	 * Resolve an Ink string id to an Actor. Resolution rules:
	 *  - "self" or "npc"  → Fallback (the dialogue owner)
	 *  - "player"         → first player pawn
	 *  - anything else    → first actor in the world whose FName matches (case-insensitive)
	 *  - no match         → Fallback
	 */
	AActor* ResolveActor(const FString& Id, AActor* Fallback) const;

private:
	UPROPERTY()
	TWeakObjectPtr<AActor> CachedDialogueOwner;

	UPROPERTY()
	TWeakObjectPtr<UInkpotStory> CachedStory;
};
