// Copyright NALWorlds Team. All Rights Reserved.
//
// UUWQuestGenLiveResolver — world-scoped resolver that turns Tracery symbol
// names like "sick_npc" or "enemy_faction" into concrete strings sourced from
// the live simulation (UWBio condition components, UWSocial faction matrix,
// UWSimulation process values, UWMaterial effects, etc.).
//
// Architecture: UWProgression must not depend on UWBio / UWSocial / UWMaterial
// / UWSimulation (those modules sit at the same layer or deliberately above
// progression in the dep graph). All cross-module access therefore goes
// through UE reflection (FindObject<UClass> + ProcessEvent) following the same
// pattern used by UWLuaState.cpp and UWInkSimulationBridge.
//
// Symbol names are matched case-insensitively. If a symbol is unknown the
// resolver returns false and the Tracery expander falls back to its existing
// behaviour (emit the literal symbol name for debug visibility).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWQuestGenLiveResolver.generated.h"

UCLASS()
class UWPROGRESSION_API UUWQuestGenLiveResolver : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/**
	 * Try to resolve a Tracery symbol against live world state.
	 *
	 * Returns true if Symbol was a known live query and a concrete candidate
	 * was found. OutValue is then set to a short, prose-ready string (typically
	 * an actor display name or a faction tag leaf). Returns false if either
	 * the symbol is not recognised or no live candidate currently exists — the
	 * caller should then fall back to the static grammar.
	 *
	 * Symbol patterns recognised (case-insensitive):
	 *   "sick_npc"          — name of a random NPC with an active UW.Condition.Disease
	 *   "wounded_npc"       — name of a random NPC with an active UW.Condition.Wound
	 *   "enemy_faction"     — leaf tag of the faction most hostile to the player
	 *   "ally_faction"      — leaf tag of the faction most friendly to the player
	 *   "hostile_actor"     — name of a random actor whose faction is hostile to player
	 *   "infected_location" — coords (as "X, Y, Z") of a UW.Contagion.Disease source
	 *   "stranger_npc"      — random NPC whose faction is Neutral/None toward player
	 *   "dying_plant"       — name of an actor with high UW.Process.Rot value
	 *   "burning_object"    — name of an actor with the UW.Material.Effect.Fire tag
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Quest|Generation")
	bool TryResolveSymbol(const FString& Symbol, FString& OutValue);

	/** Get every symbol name this resolver knows how to answer (for docs / debug). */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Quest|Generation")
	void GetKnownSymbols(TArray<FString>& OutSymbols) const;

protected:
	// --- Resolution helpers ---
	// All return false when no candidate is available. OutValue is only written
	// to on success.
	bool ResolveSickNpc(FString& OutValue) const;
	bool ResolveWoundedNpc(FString& OutValue) const;
	bool ResolveEnemyFaction(FString& OutValue) const;
	bool ResolveAllyFaction(FString& OutValue) const;
	bool ResolveHostileActor(FString& OutValue) const;
	bool ResolveInfectedLocation(FString& OutValue) const;
	bool ResolveStrangerNpc(FString& OutValue) const;
	bool ResolveBurningObject(FString& OutValue) const;
	bool ResolveDyingPlant(FString& OutValue) const;

private:
	/**
	 * Resolve an actor that has a UUWConditionComponent carrying any condition
	 * whose tag matches RootConditionTag (or one of its children, e.g.
	 * UW.Condition.Wound.Cut). Picks one candidate at random.
	 *
	 * @param RootTagStr e.g. TEXT("UW.Condition.Disease") or TEXT("UW.Condition.Wound")
	 * @param OutActor   Receives the picked actor on success.
	 * @return true if at least one matching actor exists in the world.
	 */
	bool FindActorWithConditionTag(const TCHAR* RootTagStr, AActor*& OutActor) const;

	/**
	 * Resolve the player faction. The player faction tag is found by reading
	 * the local player pawn's UUWFactionComponent (via reflection). Returns
	 * an invalid tag if it cannot be determined.
	 */
	FGameplayTag GetPlayerFaction() const;

	/**
	 * Reflect to read GetProcessValue(ProcessTag) on the UWSimulation process
	 * component attached to Actor. Returns 0.f if the component is missing or
	 * the process is not active.
	 */
	float GetProcessValueReflected(AActor* Actor, const FGameplayTag& ProcessTag) const;

	/** Friendly display name for an actor: prefers GetHumanReadableName, falls back to GetName(). */
	static FString DisplayNameOf(AActor* Actor);

	/** Cache for the random-pick helpers. Re-seeded per request. */
	mutable FRandomStream RandomStream;
};
