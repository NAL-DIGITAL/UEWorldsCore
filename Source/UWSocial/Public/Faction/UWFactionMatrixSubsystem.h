// Copyright NALWorlds Team. All Rights Reserved.
//
// Caves-of-Qud style faction reputation web.
// See docs/architecture/universal-simulation-architecture.md section 6.8.
//
// This is the one owner of faction reputation. A second subsystem,
// UUWFactionSubsystem, used to live in UWProgression and held designer-authored
// faction databases with per-player reputation components; it was removed on
// 2026-09-09 together with the rest of UWProgression/Reputation/, which had no
// consumers in code or assets. What it did — player-to-faction reputation and
// authored faction definitions — has no replacement here: this subsystem stores
// symmetric faction-to-faction entries only. See
// UWLife/docs/DUPLICATES_AND_OWNERSHIP.md §2.
//
// Faction identity tags are UWTags::Faction_* from UEWorldsCore/Core/UWSimulationTags.h.
//
// Faction-to-faction reputation is stored symmetrically (the pair {A, B} is
// canonicalised so MakeKey(A,B) == MakeKey(B,A)). Mutations cascade through
// known faction relationships: helping A automatically annoys A's enemies
// and curries favour with A's friends, scaled by CascadeStrength.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWFactionMatrixSubsystem.generated.h"

class UUWGameplayMessageSubsystem;

/**
 * Reputation entry between two factions.
 * Stored in a flat UPROPERTY TArray so it survives save/load and replication
 * without needing a TMap of unsupported key types.
 */
USTRUCT(BlueprintType)
struct UWSOCIAL_API FUWFactionPair
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "UW|Faction")
    FGameplayTag FactionA;

    UPROPERTY(BlueprintReadOnly, Category = "UW|Faction")
    FGameplayTag FactionB;

    UPROPERTY(BlueprintReadOnly, Category = "UW|Faction")
    int32 Reputation = 0;

    FUWFactionPair() = default;

    FUWFactionPair(FGameplayTag InA, FGameplayTag InB, int32 InRep)
        : FactionA(InA), FactionB(InB), Reputation(InRep) {}
};

/**
 * UUWFactionMatrixSubsystem — Per-world faction reputation matrix (CoQ pattern).
 *
 * Server-authoritative. All mutations route through ModifyReputation, which:
 *   1. Clamps to [MinReputation, MaxReputation]
 *   2. Updates the cache
 *   3. Fires OnReputationChanged
 *   4. Broadcasts a UW.Event.* message via UUWGameplayMessageSubsystem
 *      (UW.Event.KindActPerformed for positive deltas, UW.Event.RuleBroken
 *      for negative, UW.Event.CrimeCommitted once hostile threshold reached).
 */
UCLASS(BlueprintType)
class UWSOCIAL_API UUWFactionMatrixSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    // ========== USubsystem ==========
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    /** Convenience accessor from any object with a world context. */
    UFUNCTION(BlueprintPure, Category = "UW|Faction", meta = (WorldContext = "WorldContextObject"))
    static UUWFactionMatrixSubsystem* Get(const UObject* WorldContextObject);

    // ========== Reputation Read ==========

    /** Get reputation between two factions. Returns 0 if no entry. */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Faction")
    int32 GetReputation(FGameplayTag FactionA, FGameplayTag FactionB) const;

    /** Hostile if rep <= HostileThreshold (default -600). */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Faction")
    bool IsHostile(FGameplayTag A, FGameplayTag B) const;

    /** Friendly if rep >= FriendlyThreshold (default +250). */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Faction")
    bool IsFriendly(FGameplayTag A, FGameplayTag B) const;

    /** Get all reputation entries (for save/load and UI). */
    UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|Faction")
    void GetAllReputations(TArray<FUWFactionPair>& OutPairs) const;

    // ========== Reputation Write ==========

    /** Directly modify reputation between two factions (server-authoritative). */
    UFUNCTION(BlueprintCallable, Category = "UW|Faction")
    void ModifyReputation(FGameplayTag FactionA, FGameplayTag FactionB, int32 Delta);

    /** Set absolute reputation. */
    UFUNCTION(BlueprintCallable, Category = "UW|Faction")
    void SetReputation(FGameplayTag FactionA, FGameplayTag FactionB, int32 Value);

    /**
     * Record an action by ActorFaction against TargetFaction.
     * KEY BEHAVIOR (CoQ pattern): cascades through faction-to-faction relationships.
     *   - If FactionX likes TargetFaction, FactionX's rep with ActorFaction also decreases proportionally.
     *   - If FactionX hates TargetFaction, FactionX's rep with ActorFaction INCREASES (enemy of enemy).
     * Cascade magnitude = |XtoTarget|/1000 * |Delta| * CascadeStrength.
     */
    UFUNCTION(BlueprintCallable, Category = "UW|Faction")
    void RecordActionAgainstFaction(FGameplayTag ActorFaction, FGameplayTag TargetFaction, int32 Delta);

    /** Initialize faction-to-faction baseline (only if no existing entry; never overwrites runtime state). */
    UFUNCTION(BlueprintCallable, Category = "UW|Faction")
    void SetFactionBaseline(FGameplayTag A, FGameplayTag B, int32 BaselineReputation);

    // ========== Tuning ==========

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Faction|Thresholds")
    int32 HostileThreshold = -600;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Faction|Thresholds")
    int32 FriendlyThreshold = 250;

    /** Cascade strength: when actor does X to target, factions related to target receive |X|*CascadeStrength scaled by their rep with target. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Faction|Cascade")
    float CascadeStrength = 0.5f;

    /** Cascade ignores faction relationships weaker than this (|rep| <= NoticeableRelationship). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Faction|Cascade")
    int32 NoticeableRelationship = 50;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Faction|Thresholds")
    int32 MinReputation = -1000;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Faction|Thresholds")
    int32 MaxReputation = 1000;

    // ========== Events ==========

    DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnReputationChanged,
        FGameplayTag, A,
        FGameplayTag, B,
        int32, NewValue);

    UPROPERTY(BlueprintAssignable, Category = "UW|Faction|Events")
    FOnReputationChanged OnReputationChanged;

private:
    /**
     * Reputation source-of-truth, replicated and saved as a flat array.
     * Storage is canonicalised (FactionA hash < FactionB hash) so the pair
     * {A, B} appears at most once. Order of iteration is not guaranteed.
     */
    UPROPERTY()
    TArray<FUWFactionPair> Reputations;

    /** O(1) lookup cache keyed by canonical pair hash. Rebuilt on demand. */
    mutable TMap<uint64, int32> ReputationCache;
    mutable bool bCacheDirty = true;

    /** Compute the symmetric (order-independent) key for a faction pair. */
    static uint64 MakeKey(FGameplayTag A, FGameplayTag B);

    void InvalidateCache() { bCacheDirty = true; }
    void RebuildCacheIfDirty() const;

    /** Find existing entry (by canonical key) or INDEX_NONE. */
    int32 FindEntryIndex(FGameplayTag A, FGameplayTag B) const;

    /** Internal: clamp value, set/insert, mark cache dirty. Returns new value. */
    int32 SetReputationInternal(FGameplayTag A, FGameplayTag B, int32 Value);

    /** Broadcast a UW.Event.* gameplay message describing the reputation change. */
    void BroadcastReputationEvent(FGameplayTag A, FGameplayTag B, int32 Delta, int32 NewValue) const;
};
