// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UWAutoBattlerTypes.generated.h"

/**
 * AutoBattler / Autochess types.
 *
 * Genre primer (TFT / Underlords / Dota Auto Chess):
 *   - Match is round-based: Preparation -> Combat -> RoundEnd loop.
 *   - During Preparation: buy/sell units from a randomly rolled shop, drag from
 *     bench to board, position units on an 8x8 board.
 *   - During Combat: opponent boards are auto-resolved by the combat simulator.
 *     Players are passive — no input. Loser takes damage based on remaining
 *     enemy units / round number.
 *   - Synergies: 3-of-Mage, 4-of-Ranger, etc. activate stacking buffs once a
 *     threshold (T1/T2/T3) is met. The PlayerState's board composition drives
 *     synergy tiers each Combat phase.
 *   - Star levels: 3 copies of a Tier-N unit merge into 1 Star-2 unit
 *     (stronger stats); 3 Star-2 merge into Star-3.
 *
 * These USTRUCTs are net-trivial (no UObjects, only plain data) so they are
 * safe to replicate inside FUWAutoBattlerPlayerState arrays.
 */

/** Static, designer-authored unit definition. Lives in a registry keyed by UnitID. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWAutoBattlerUnitData
{
    GENERATED_BODY()

    /** Stable identifier. Used by shop offers, bench/board instances, ability registry. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit")
    FName UnitID;

    /** Visual / archetype class name (e.g. "Mage", "Warrior"). Drives icon lookup. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit")
    FName ClassName;

    /** Tier 1-5. Higher tier = rarer roll, costs more, stronger base stats. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit", meta = (ClampMin = "1", ClampMax = "5"))
    int32 Tier = 1;

    /** Gold cost to buy from the shop. Convention: equals Tier in classic autochess. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit", meta = (ClampMin = "1"))
    int32 Cost = 1;

    /** Star-1 base hitpoints. Star-2 ~= 1.8x, Star-3 ~= 3.2x (applied in simulator). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit", meta = (ClampMin = "1.0"))
    float MaxHP = 500.0f;

    /** Base damage per attack. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit", meta = (ClampMin = "0.0"))
    float Damage = 50.0f;

    /** Attacks per second. 0.75-1.5 is the genre-typical range. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit", meta = (ClampMin = "0.1"))
    float AttackSpeed = 1.0f;

    /** Attack range in board cells. 1 = melee, 3-6 = ranged. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit", meta = (ClampMin = "1.0"))
    float Range = 1.0f;

    /** Loose tags (UW.AutoBattler.Trait.*) — used for AI hooks and UI filtering. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit")
    FGameplayTagContainer Traits;

    /** Synergy IDs this unit contributes to (e.g. {"Mage", "Human"}). */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit")
    TArray<FName> Synergies;

    /** Optional ability ID fired when unit reaches full mana in combat. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit")
    FName AbilityID;

    /** Description shown in shop tooltip. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Unit")
    FName Description;
};

/** A live instance of a unit owned by a player — bench or board. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWAutoBattlerUnitInstance
{
    GENERATED_BODY()

    /** Reference to the UnitData by ID. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Instance")
    FName UnitID;

    /** 1 / 2 / 3. Merging 3 same-Star units of same UnitID upgrades to next star. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Instance", meta = (ClampMin = "1", ClampMax = "3"))
    int32 StarLevel = 1;

    /** Position on the 8x8 board. (-1,-1) = on bench (not deployed). */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Instance")
    FIntPoint BoardPos = FIntPoint(-1, -1);

    /** Live HP during combat simulation. Reset between rounds. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Instance")
    float CurrentHP = 0.0f;

    /** Live mana during combat. Fires AbilityID at 100. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Instance")
    float Mana = 0.0f;

    /** True while this instance is still alive in the running simulation. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Instance")
    bool bAlive = true;

    /** Optional visual actor spawned for this instance. Null until placed on a board primitive. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Instance")
    TObjectPtr<AActor> SpawnedActor = nullptr;
};

/** Synergy definition: how many units of trait X grant which tier of buff. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWAutoBattlerSynergy
{
    GENERATED_BODY()

    /** Synergy key matching FUWAutoBattlerUnitData::Synergies entries. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Synergy")
    FName SynergyID;

    /** Ascending unit-count thresholds. e.g. {3, 5, 7} → T1 @3, T2 @5, T3 @7. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Synergy")
    TArray<int32> Thresholds;

    /** Effect ID resolved per threshold tier — parallel array to Thresholds. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AutoBattler|Synergy")
    TArray<FName> EffectIDs;
};

/** Per-player rolled shop (5 randomly-selected unit IDs by default). */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWAutoBattlerShopOffer
{
    GENERATED_BODY()

    /** UnitIDs available to purchase. Length == shop size, e.g. 5. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Shop")
    TArray<FName> AvailableUnits;
};

/** Complete per-player state — bench, board, gold, HP, win/loss history, current shop. */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWAutoBattlerPlayerState
{
    GENERATED_BODY()

    /** Bench: units bought but not deployed. Capacity typically 9. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    TArray<FUWAutoBattlerUnitInstance> Bench;

    /** Board: deployed units. Capacity == player level (1..9). */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    TArray<FUWAutoBattlerUnitInstance> Board;

    /** Gold balance. Income at round end is base + interest + streak bonus. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    int32 Gold = 0;

    /** Player health. Reaches 0 → eliminated. Typical start: 100. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    int32 HP = 100;

    /** Wins counter. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    int32 Wins = 0;

    /** Losses counter. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    int32 Losses = 0;

    /** Current win/loss streak. Positive = winstreak, negative = losestreak. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    int32 Streak = 0;

    /** Player level — gates max Board size and shop tier odds. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player", meta = (ClampMin = "1"))
    int32 Level = 1;

    /** XP toward next level. Each LevelUp() call also costs gold. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    int32 XP = 0;

    /** Most recent rolled shop. Refreshed by RefreshShop() and StartRound(). */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    FUWAutoBattlerShopOffer Shop;

    /** True once HP hits zero. */
    UPROPERTY(BlueprintReadWrite, Category = "AutoBattler|Player")
    bool bEliminated = false;
};

/** Match phase. Subsystem cycles Preparation → Combat → RoundEnd → Preparation … */
UENUM(BlueprintType)
enum class EUWAutoBattlerPhase : uint8
{
    /** Buy / sell / position. Real-time, ~30s by default. */
    Preparation,
    /** Auto-resolved combats running. Players are passive. */
    Combat,
    /** Shop refresh + income paid. Same frame as the next Preparation transition,
     *  but logically separate so observers can react. */
    ShopRefresh,
    /** Loss damage applied, eliminated players marked. */
    RoundEnd
};
