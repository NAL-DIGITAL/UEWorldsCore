// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AutoBattler/UWAutoBattlerTypes.h"
#include "UWAutoBattlerSubsystem.generated.h"

class UUWAutoBattlerCombatSimulator;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnAutoBattlerRoundStarted, int32, RoundNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnAutoBattlerCombatStarted, int32, PlayerID1, int32, PlayerID2);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnAutoBattlerPlayerEliminated, int32, PlayerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnAutoBattlerGameEnded, int32, WinnerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnAutoBattlerPhaseChanged, int32, RoundNumber, EUWAutoBattlerPhase, NewPhase);

/**
 * UWAutoBattlerSubsystem — Per-world coordinator for an autochess match.
 *
 * Holds the unit registry, the synergy registry, every active player's state,
 * and the round / phase clock. Round flow:
 *
 *     StartRound (Preparation, players act) ──30s─▶ StartCombat ──pair players,
 *     run sim per pair──▶ EndRound (apply damage, increment round) ──▶ StartRound …
 *
 * Players are identified by an arbitrary int32 ID. Mapping from PlayerID to
 * PlayerController is the caller's responsibility (kept loose so the same
 * subsystem can serve singleplayer bot-only matches and 8-player MP).
 *
 * Threading: every public mutation is GT-bound. No async work happens here —
 * combat simulation is synchronous and capped at ~5ms per battle (see
 * UUWAutoBattlerCombatSimulator).
 *
 * WorldSubsystem (not GameInstance) because an autochess match is per-world.
 */
UCLASS()
class UWGAMEPLAY_API UUWAutoBattlerSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // ========== Registration ==========

    /** Register or replace a unit definition. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Registry")
    void RegisterUnit(const FUWAutoBattlerUnitData& UnitData);

    /** Register or replace a synergy definition. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Registry")
    void RegisterSynergy(const FUWAutoBattlerSynergy& Synergy);

    /** Get unit data by ID. Const pointer for safe read access; null if missing. */
    const FUWAutoBattlerUnitData* FindUnitData(FName UnitID) const;

    /** Returns all registered unit IDs (used by shop roller / debug UI). */
    UFUNCTION(BlueprintPure, Category = "AutoBattler|Registry")
    TArray<FName> GetAllUnitIDs() const;

    // ========== Players ==========

    /** Register a new player. Idempotent — re-registering resets state. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Players")
    void RegisterPlayer(int32 PlayerID);

    /** Read player state. Returns nullptr if player not registered. */
    const FUWAutoBattlerPlayerState* GetPlayerState(int32 PlayerID) const;

    /** Read all player IDs currently in the match. */
    UFUNCTION(BlueprintPure, Category = "AutoBattler|Players")
    TArray<int32> GetAllPlayerIDs() const;

    /** Count of players still alive (HP > 0). */
    UFUNCTION(BlueprintPure, Category = "AutoBattler|Players")
    int32 GetAlivePlayerCount() const;

    // ========== Phase Flow ==========

    /** Begin a new round: transitions to Preparation, refreshes shops, pays income. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Flow")
    void StartRound();

    /** End preparation and start combat: pairs surviving players, simulates each pair. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Flow")
    void StartCombat();

    /** Apply loss damage, refresh shops for next round, broadcast eliminations. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Flow")
    void EndRound();

    /** Read the current round number (starts at 1 after first StartRound). */
    UFUNCTION(BlueprintPure, Category = "AutoBattler|Flow")
    int32 GetCurrentRound() const { return CurrentRound; }

    /** Read the current phase. */
    UFUNCTION(BlueprintPure, Category = "AutoBattler|Flow")
    EUWAutoBattlerPhase GetCurrentPhase() const { return CurrentPhase; }

    // ========== Player Actions ==========

    /** Move a unit from bench to board at the given board position.
     *  @return true on success, false if PlayerID/BenchIdx is invalid or board is full. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Actions")
    bool PlaceUnit(int32 PlayerID, int32 BenchIdx, FIntPoint BoardPos);

    /** Sell a unit from bench, refunding (Cost * Star) gold. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Actions")
    bool SellUnit(int32 PlayerID, int32 BenchIdx);

    /** Buy ShopIdx from player's current shop. Auto-merges to higher star levels. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Actions")
    bool BuyUnit(int32 PlayerID, int32 ShopIdx);

    /** Reroll shop. Costs 2 gold unless bFree (start-of-round refresh). */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Actions")
    bool RefreshShop(int32 PlayerID, bool bFree);

    /** Pay XP to increase player level (raises board capacity). */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Actions")
    bool LevelUp(int32 PlayerID);

    // ========== Synergy Math ==========

    /** For each known SynergyID, return the activated tier index (0 = none, 1..N).
     *  Tier N = thresholds[N-1] units of that synergy are on the board. */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Synergy")
    TMap<FName, int32> CalculateSynergyTier(const FUWAutoBattlerPlayerState& PlayerState) const;

    // ========== Economy ==========

    /** Compute next-round gold income for a player. Formula:
     *    base(5) + interest(min(Gold/10, 5)) + streak bonus + win bonus(1 if winLastRound). */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Economy")
    int32 GoldIncome(int32 PlayerID) const;

    // ========== Delegates ==========

    UPROPERTY(BlueprintAssignable, Category = "AutoBattler|Events")
    FUWOnAutoBattlerRoundStarted OnRoundStarted;

    UPROPERTY(BlueprintAssignable, Category = "AutoBattler|Events")
    FUWOnAutoBattlerCombatStarted OnCombatStarted;

    UPROPERTY(BlueprintAssignable, Category = "AutoBattler|Events")
    FUWOnAutoBattlerPlayerEliminated OnPlayerEliminated;

    UPROPERTY(BlueprintAssignable, Category = "AutoBattler|Events")
    FUWOnAutoBattlerGameEnded OnGameEnded;

    UPROPERTY(BlueprintAssignable, Category = "AutoBattler|Events")
    FUWOnAutoBattlerPhaseChanged OnPhaseChanged;

    // ========== Configuration ==========

    /** Bench capacity (per player). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Config", meta = (ClampMin = "1"))
    int32 BenchCapacity = 9;

    /** Shop size: how many UnitIDs are rolled per refresh. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Config", meta = (ClampMin = "1"))
    int32 ShopSize = 5;

    /** Cost of a manual shop refresh. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Config", meta = (ClampMin = "0"))
    int32 ShopRefreshCost = 2;

    /** Cost to level up. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Config", meta = (ClampMin = "0"))
    int32 LevelUpCost = 4;

    /** Starting gold per player. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Config", meta = (ClampMin = "0"))
    int32 StartingGold = 0;

    /** Starting HP per player. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Config", meta = (ClampMin = "1"))
    int32 StartingHP = 100;

    /** Base loss-damage applied to a defeated player each round. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Config", meta = (ClampMin = "0"))
    int32 BaseLossDamage = 2;

    /** Combat simulator instance — lazily created. Subclasses can swap to a custom resolver. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Config")
    TSubclassOf<UUWAutoBattlerCombatSimulator> SimulatorClass;

    // ========== Determinism ==========

    /**
     * Seed the whole match. Shop rolls, combat pairing and every battle's crit
     * rolls are drawn from this one stream, so a match is a pure function of
     * (seed, player inputs): replaying the inputs against the same seed
     * reproduces the match exactly.
     *
     * Call before the first StartRound. Calling it again rewinds the stream.
     */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Match")
    void SetMatchSeed(int32 InSeed);

    /** Seed last passed to SetMatchSeed. Store it with the match record. */
    UFUNCTION(BlueprintPure, Category = "AutoBattler|Match")
    int32 GetMatchSeed() const { return MatchSeed; }

protected:
    /** Seed last passed to SetMatchSeed. */
    UPROPERTY(BlueprintReadOnly, Category = "AutoBattler|Match")
    int32 MatchSeed = 0;

    /**
     * The only source of randomness in the match. Mutable because pairing is a
     * const query that still has to advance the stream -- the RNG cursor is
     * match state, not a cache.
     */
    mutable FRandomStream MatchRng;

    /** Round counter, starts at 0 (StartRound bumps to 1). */
    UPROPERTY(BlueprintReadOnly, Category = "AutoBattler|State")
    int32 CurrentRound = 0;

    /** Active phase. */
    UPROPERTY(BlueprintReadOnly, Category = "AutoBattler|State")
    EUWAutoBattlerPhase CurrentPhase = EUWAutoBattlerPhase::Preparation;

    /** Live player states keyed by PlayerID. */
    UPROPERTY()
    TMap<int32, FUWAutoBattlerPlayerState> PlayerStates;

    /** Unit registry (read-only after registration; we treat reassignment as overwrite). */
    UPROPERTY()
    TMap<FName, FUWAutoBattlerUnitData> Units;

    /** Synergy registry. */
    UPROPERTY()
    TArray<FUWAutoBattlerSynergy> Synergies;

    /** Cached simulator instance. */
    UPROPERTY()
    TObjectPtr<UUWAutoBattlerCombatSimulator> Simulator;

    /** Roll a fresh shop for a player based on their Level and the unit pool. */
    void RollShopForPlayer(int32 PlayerID);

    /** Get/create the simulator instance. */
    UUWAutoBattlerCombatSimulator* GetOrCreateSimulator();

    /** Try to auto-merge 3 same-UnitID/StarLevel units on the bench/board into Star+1. */
    void TryAutoMergeForPlayer(int32 PlayerID, FName UnitID);

    /** Broadcast a phase transition. */
    void TransitionPhase(EUWAutoBattlerPhase NewPhase);

    /** Pair players for combat. Bots placeholder pair against last surviving player or themselves. */
    void PairPlayersForCombat(TArray<TPair<int32, int32>>& OutPairs) const;

    /** Effective per-level board capacity (returns Level, clamped to [1, 9]). */
    int32 GetBoardCapacityForLevel(int32 Level) const;
};
