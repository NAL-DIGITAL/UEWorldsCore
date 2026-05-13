// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Incremental/UWBigNumber.h"
#include "UWIncrementalTypes.generated.h"

/**
 * Static definition of a single generator (an idle "building").
 *
 * Generators produce a configured resource every tick. Buying more copies
 * stacks production linearly; cost scales geometrically by CostScalar.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWGeneratorData
{
	GENERATED_BODY()

	/** Stable identifier (e.g. "Farm", "Mine"). Used by all subsystem APIs. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FName GeneratorID;

	/** Per-second production of a single owned unit at upgrade level 0, before multipliers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FUWBigNumber BaseProduction;

	/** Cost of the FIRST copy. Subsequent copies cost BaseCost * CostScalar^OwnedCount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FUWBigNumber CostBase;

	/** Geometric cost multiplier per copy owned. 1.07 - 1.15 is the canonical idle-game range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental", meta = (ClampMin = "1.0"))
	double CostScalar = 1.15;

	/** Resource produced. Resources are opaque names; the economy/resource pool listens to ResourceChanged. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FName ProducedResource;

	/** Resource used to purchase this generator. Defaults to ProducedResource if left None. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FName CostResource;

	/** Display name. Optional — tooling can fall back to GeneratorID. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FText DisplayName;

	/** Hard cap on owned count. 0 = uncapped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental", meta = (ClampMin = "0"))
	int32 MaxOwned = 0;

	/** Optional cooldown (seconds) between manual triggers. 0 = none. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental", meta = (ClampMin = "0"))
	double ManualCooldown = 0.0;
};

/**
 * Definition of an upgrade — a flat multiplier applied to a generator's output.
 * Multiple upgrades stack multiplicatively.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWUpgradeData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FName UpgradeID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FName TargetGeneratorID;

	/** Multiplier applied to the target generator's BaseProduction per level. e.g. 2.0 = double output. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental", meta = (ClampMin = "1.0"))
	double Multiplier = 2.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FUWBigNumber Cost;

	/** Hard cap on upgrade level. <=0 means infinite. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	int32 MaxLevel = 1;

	/** Currency required for the upgrade. Defaults to the target generator's CostResource if None. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FName CostResource;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FText DisplayName;
};

/**
 * Persistent prestige currency. Survives DoPrestige() and applies a global
 * production multiplier scaled by Amount.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWPrestigeCurrency
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FName CurrencyID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FUWBigNumber Amount;
};

/**
 * Runtime state for a generator: how many the player owns, current upgrade
 * level, and remaining cooldown for the manual click action (if any).
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWGeneratorState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FName GeneratorID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	int32 OwnedCount = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	int32 UpgradeLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	double CooldownRemaining = 0.0;
};

/**
 * Per-upgrade purchased level state. Tracked separately from generator state
 * because one generator can have many distinct upgrades on its UpgradePath.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWUpgradeState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FName UpgradeID;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	int32 Level = 0;
};

/**
 * Snapshot of subsystem state suitable for save/load. Only persistent data —
 * cooldown timers are reset at load time to avoid weird offline behaviour.
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWIncrementalSaveState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	TArray<FUWGeneratorState> Generators;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	TArray<FUWUpgradeState> Upgrades;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	TArray<FUWPrestigeCurrency> PrestigeCurrencies;

	/** Cumulative resource earned across all runs, used as the basis for prestige reward. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FUWBigNumber LifetimeEarned;

	/** Cumulative resource earned during the current prestige run only. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	FUWBigNumber RunEarned;

	/** Number of completed prestige cycles. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental")
	int32 PrestigeCount = 0;
};
