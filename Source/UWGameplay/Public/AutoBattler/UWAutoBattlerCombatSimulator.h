// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "AutoBattler/UWAutoBattlerTypes.h"
#include "UWAutoBattlerCombatSimulator.generated.h"

class UUWAutoBattlerSubsystem;

/**
 * Synchronous combat resolver for two autobattler boards.
 *
 * Why a UObject instead of a free function?
 *   - Hot-reloadable by designers via Blueprint subclass (override SimulateBattle
 *     to plug in alternative resolvers — e.g. a deterministic seeded version
 *     for replays or a remote one for server-authoritative play).
 *   - Holds simulation tuning knobs that we expose to designers.
 *
 * Determinism: the class draws from its own FRandomStream and never from the
 * global FMath::Rand family, so a given (seed, boards, tuning) triple always
 * resolves to the same winner and the same damage -- in this process, in another
 * process, and on a server. Callers that care must call SetSeed first;
 * UUWAutoBattlerSubsystem::SetMatchSeed does it for them once per battle.
 * Covered by UWTests.Gameplay.AutoBattler.*.
 *
 * Algorithm (no engine ticks):
 *   1. Deep-copy both boards into working buffers (so caller's data is preserved).
 *   2. Apply synergy buffs / star-level multipliers once.
 *   3. Step in fixed dt (0.1s). Each step every alive unit:
 *      a. picks nearest enemy by Chebyshev distance on the 8x8 grid,
 *      b. if within Range, accumulates AttackSpeed*dt onto an internal attack
 *         timer; whenever timer >= 1.0 we deal Damage (with crit roll), tick mana,
 *      c. otherwise pathfinds 1 cell closer (linear interpolation).
 *   4. Round ends when one side is fully dead or 5 simulated seconds elapse
 *      (50 steps). Tie = -1 winner index, both sides take partial damage.
 */
UCLASS(BlueprintType, Blueprintable)
class UWGAMEPLAY_API UUWAutoBattlerCombatSimulator : public UObject
{
    GENERATED_BODY()

public:
    UUWAutoBattlerCombatSimulator();

    /**
     * Simulate the combat between two boards.
     *
     * @param Board1            Player A's board (copied, not mutated externally).
     * @param Board2            Player B's board (copied, not mutated externally).
     * @param OutDamageDealt    Loss damage owed to the loser (round# + survivor count).
     * @param OutWinnerIdx      0 = Board1 won, 1 = Board2 won, -1 = tie/timeout.
     * @param Synergies         Active synergies — used to look up buff effects.
     * @param Player1Synergies  SynergyID → tier index already calculated by subsystem.
     * @param Player2Synergies  Same for player 2.
     * @param RoundNumber       Used to scale the loss damage formula.
     *
     * Note: TMap<FName,int32> is fine here because this is a plain UFUNCTION
     * (not a RPC). UE 5.7 UHT only forbids TMap on replicated RPC params.
     */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Combat")
    void SimulateBattle(
        const TArray<FUWAutoBattlerUnitInstance>& Board1,
        const TArray<FUWAutoBattlerUnitInstance>& Board2,
        const TArray<FUWAutoBattlerSynergy>& Synergies,
        const TMap<FName, int32>& Player1Synergies,
        const TMap<FName, int32>& Player2Synergies,
        int32 RoundNumber,
        int32& OutDamageDealt,
        int32& OutWinnerIdx);

    // ========== Tuning ==========

    /** Fixed simulation step. 0.1s = 10Hz tick, good resolution for 5s windows. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Combat", meta = (ClampMin = "0.01"))
    float StepSeconds = 0.1f;

    /** Hard cap. Genre standard is 30-45s; we shortcut to 5s to keep server cost low. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Combat", meta = (ClampMin = "1.0"))
    float MaxSimulationSeconds = 5.0f;

    /** Crit chance applied per attack. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Combat", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float CritChance = 0.10f;

    /** Crit damage multiplier. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Combat", meta = (ClampMin = "1.0"))
    float CritMultiplier = 1.75f;

    /** HP/Damage scalars per star level. Index 0=Star1, 1=Star2, 2=Star3. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Combat")
    TArray<float> StarHPMultipliers = { 1.0f, 1.8f, 3.2f };

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Combat")
    TArray<float> StarDamageMultipliers = { 1.0f, 1.8f, 3.2f };

    // ========== Determinism ==========

    /**
     * Seed this simulator's RNG. Rewinds the stream, so calling it again with
     * the same value replays the previous battle exactly.
     *
     * Must be called before SimulateBattle by anyone who needs reproducibility
     * (replays, server-authoritative play, tests). Without it the simulator is
     * still deterministic -- it just starts from seed 0 on construction.
     */
    UFUNCTION(BlueprintCallable, Category = "AutoBattler|Combat")
    void SetSeed(int32 InSeed);

    /** Seed last passed to SetSeed. Record it alongside a match to replay it. */
    UFUNCTION(BlueprintPure, Category = "AutoBattler|Combat")
    int32 GetSeed() const { return Seed; }

protected:
    /** Seed last passed to SetSeed. */
    UPROPERTY(BlueprintReadOnly, Category = "AutoBattler|Combat")
    int32 Seed = 0;

    /** The only source of randomness in this class. See SetSeed. */
    FRandomStream Rng;

    /** Find the nearest *alive* enemy index in OtherBoard. -1 if none. */
    int32 FindNearestEnemy(const FUWAutoBattlerUnitInstance& Self,
                           const TArray<FUWAutoBattlerUnitInstance>& OtherBoard) const;

    /** Apply synergy buffs / star multipliers to Board in-place before stepping. */
    void ApplyPreCombatBuffs(TArray<FUWAutoBattlerUnitInstance>& Board,
                             const TArray<FUWAutoBattlerSynergy>& Synergies,
                             const TMap<FName, int32>& PlayerSynergies,
                             TArray<float>& OutEffectiveHP,
                             TArray<float>& OutEffectiveDmg) const;

    /** Cached UnitData lookup. Filled once per SimulateBattle from the subsystem. */
    TWeakObjectPtr<UUWAutoBattlerSubsystem> CachedSubsystem;

    /** Locate UnitData by ID via the cached subsystem. Null if not registered. */
    const FUWAutoBattlerUnitData* FindUnitData(FName UnitID) const;
};
