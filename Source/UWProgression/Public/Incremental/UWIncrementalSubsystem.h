// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "Save/IUWModuleSaveable.h"
#include "Incremental/UWBigNumber.h"
#include "Incremental/UWIncrementalTypes.h"
#include "UWIncrementalSubsystem.generated.h"

class UUWIncrementalGeneratorAsset;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnGeneratorPurchased,
	FName, GeneratorID, int32, NewOwnedCount);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnUpgradePurchased,
	FName, UpgradeID);

/**
 * Fired whenever the incremental subsystem produces or consumes a resource.
 *
 * Subscribed-to by the economy (UUWEconomySubsystem) so generator output flows
 * into the regular currency wallet — keeps the incremental module decoupled
 * from the economy module's specifics.
 *
 * NOTE: positive Delta = resource produced, negative = spent on purchase.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnIncrementalResourceChanged,
	FName, ResourceID, const FUWBigNumber&, Delta);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnPrestige,
	int32, NewPrestigeCount, const FUWBigNumber&, PrestigeAwarded);

/**
 * GameInstance subsystem that drives idle/clicker mechanics:
 *
 *   - Generators (production buildings) that produce resources per second
 *   - Upgrades (multiplicative bonuses to specific generators)
 *   - Prestige cycle (reset run, earn permanent multiplier currency)
 *   - Manual click contributions via UUWClickerComponent
 *
 * The subsystem does NOT depend on UWEconomy. Resource flow is exposed via
 * the OnResourceChanged delegate — clients (typically UUWEconomySubsystem)
 * subscribe to convert produced resources into wallet balances. Resource
 * spend on purchases queries the OnGivePlayerCurrency core delegate
 * (FUWCoreDelegates::OnGivePlayerCurrency, negative amount) when set;
 * otherwise the subsystem falls back to an internal resource pool.
 *
 * Ticks via FTickableGameObject at a configurable interval (default 0.1s)
 * to avoid hot-path work every frame for state that updates slowly.
 */
UCLASS()
class UWPROGRESSION_API UUWIncrementalSubsystem
	: public UGameInstanceSubsystem
	, public FTickableGameObject
	, public IUWModuleSaveable
{
	GENERATED_BODY()

public:
	// --- UGameInstanceSubsystem ---
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- FTickableGameObject ---
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override;
	virtual ETickableTickType GetTickableTickType() const override { return ETickableTickType::Always; }

	// --- IUWModuleSaveable ---
	virtual FName GetSaveKey() const override { return FName(TEXT("Incremental")); }
	virtual void WriteSaveData(FMemoryWriter& Ar) override;
	virtual void ReadSaveData(FMemoryReader& Ar) override;

	// === Registration ===

	/**
	 * Register a single generator definition. Idempotent on GeneratorID —
	 * re-registering replaces the static data but preserves runtime state.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Registration")
	void RegisterGenerator(const FUWGeneratorData& Data);

	/** Register a static upgrade. Idempotent on UpgradeID. */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Registration")
	void RegisterUpgrade(const FUWUpgradeData& Data);

	/**
	 * Register the generator + upgrade bundle defined by a data asset.
	 * Use this from BeginPlay or a startup callback to populate the subsystem
	 * from designer-authored UPrimaryDataAssets.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Registration")
	void RegisterFromAsset(const UUWIncrementalGeneratorAsset* Asset);

	// === Purchases ===

	/**
	 * Attempt to purchase Count copies of a generator. Atomic — if total cost
	 * cannot be paid, nothing is purchased. Returns the number of copies
	 * actually purchased (0 on failure).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Purchase")
	int32 PurchaseGenerator(FName GeneratorID, int32 Count = 1);

	/** Attempt to purchase the next level of an upgrade. */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Purchase")
	bool PurchaseUpgrade(FName UpgradeID);

	/** Cost to purchase the next Count copies of a generator. */
	UFUNCTION(BlueprintPure, Category = "UW|Incremental|Purchase")
	FUWBigNumber GetGeneratorCost(FName GeneratorID, int32 Count = 1) const;

	/** Cost of the next upgrade level. Returns BigNumber zero if maxed. */
	UFUNCTION(BlueprintPure, Category = "UW|Incremental|Purchase")
	FUWBigNumber GetUpgradeCost(FName UpgradeID) const;

	// === Production / Query ===

	/** Total production rate per second for a resource, summed across all owned generators. */
	UFUNCTION(BlueprintPure, Category = "UW|Incremental|Query")
	FUWBigNumber GetProductionRate(FName Resource) const;

	/** Per-unit production for a single generator (BaseProduction * upgrades * prestige multiplier). */
	UFUNCTION(BlueprintPure, Category = "UW|Incremental|Query")
	FUWBigNumber GetGeneratorPerUnitProduction(FName GeneratorID) const;

	/** Runtime state lookup. Returns zero state if unknown. */
	UFUNCTION(BlueprintPure, Category = "UW|Incremental|Query")
	FUWGeneratorState GetGeneratorState(FName GeneratorID) const;

	/** Aggregate global multiplier applied on top of generator-specific upgrades. */
	UFUNCTION(BlueprintPure, Category = "UW|Incremental|Query")
	double GetPrestigeMultiplier() const;

	/** Sum of prestige currency held. */
	UFUNCTION(BlueprintPure, Category = "UW|Incremental|Query")
	FUWBigNumber GetPrestigeCurrency(FName CurrencyID) const;

	/**
	 * Manually credit production for one generator. Used by UUWClickerComponent —
	 * scales the per-unit production by ClickPower and respects per-generator
	 * manual cooldown.
	 */
	bool ApplyManualClick(FName GeneratorID, double ClickPower);

	/**
	 * Drive production. Normally called automatically from Tick(), but
	 * exposed for unit tests and offline-progress catch-up.
	 */
	void TickProduction(float DeltaSeconds);

	// === Prestige ===

	/**
	 * Compute the prestige reward that would be awarded if DoPrestige were
	 * called right now. Formula: floor(sqrt(LifetimeEarned) / 10). Subclass
	 * via UPROPERTY-configured PrestigeRoot/PrestigeScale to tune the curve.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|Incremental|Prestige")
	FUWBigNumber CalculatePrestigeReward() const;

	/**
	 * Trigger a prestige cycle: award prestige currency, wipe generator
	 * owned counts and upgrade levels, keep LifetimeEarned and prestige
	 * multiplier. Returns the amount of currency awarded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Prestige")
	FUWBigNumber DoPrestige();

	// === Save/Load ===

	/** Capture full state to FUWIncrementalSaveState (mostly for Blueprint use). */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Save")
	FUWIncrementalSaveState SaveState() const;

	/** Restore from FUWIncrementalSaveState (mostly for Blueprint use). */
	UFUNCTION(BlueprintCallable, Category = "UW|Incremental|Save")
	void LoadState(const FUWIncrementalSaveState& State);

	// === Configuration ===

	/** Tick interval in seconds. Updates between ticks are accumulated into the next call. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Config", meta = (ClampMin = "0.0"))
	float TickInterval = 0.1f;

	/** Currency ID the prestige reward credits to. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Config")
	FName PrestigeCurrencyID = TEXT("Prestige");

	/**
	 * Per-point multiplier from prestige currency. Final multiplier =
	 * 1 + PrestigePerPointMultiplier * PrestigeAmount. Default 0.02 = +2% per point.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Config", meta = (ClampMin = "0.0"))
	double PrestigePerPointMultiplier = 0.02;

	/**
	 * Exponent applied to LifetimeEarned when calculating prestige reward.
	 * Standard is 0.5 (square root). Lower = slower prestige growth.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Config", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	double PrestigeRoot = 0.5;

	/** Divisor on the prestige formula output. Higher = fewer prestige points. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Config", meta = (ClampMin = "0.000001"))
	double PrestigeScale = 10.0;

	/**
	 * Minimum lifetime earnings before prestige unlocks. Prevents trivial
	 * prestige farming at the start of a run.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Incremental|Config")
	FUWBigNumber PrestigeMinimumLifetime;

	// === Events ===

	UPROPERTY(BlueprintAssignable, Category = "UW|Incremental|Events")
	FUWOnGeneratorPurchased OnGeneratorPurchased;

	UPROPERTY(BlueprintAssignable, Category = "UW|Incremental|Events")
	FUWOnUpgradePurchased OnUpgradePurchased;

	UPROPERTY(BlueprintAssignable, Category = "UW|Incremental|Events")
	FUWOnIncrementalResourceChanged OnResourceChanged;

	UPROPERTY(BlueprintAssignable, Category = "UW|Incremental|Events")
	FUWOnPrestige OnPrestige;

protected:
	// Static data tables, keyed by their ID for O(log n) lookup.
	UPROPERTY()
	TMap<FName, FUWGeneratorData> Generators;

	UPROPERTY()
	TMap<FName, FUWUpgradeData> Upgrades;

	// Mutable runtime state. Generator/Upgrade IDs in these maps mirror Generators/Upgrades above.
	UPROPERTY()
	TMap<FName, FUWGeneratorState> GeneratorStates;

	UPROPERTY()
	TMap<FName, FUWUpgradeState> UpgradeStates;

	UPROPERTY()
	TArray<FUWPrestigeCurrency> PrestigeCurrencies;

	UPROPERTY()
	FUWBigNumber LifetimeEarned;

	UPROPERTY()
	FUWBigNumber RunEarned;

	UPROPERTY()
	int32 PrestigeCount = 0;

	/** Accumulator for fractional tick intervals. */
	float TickAccumulator = 0.0f;

	/**
	 * Fallback resource pool used for purchases when no external economy is
	 * wired to OnGivePlayerCurrency. Keeps the subsystem usable in isolation
	 * (tests, sandboxes, mods).
	 */
	UPROPERTY()
	TMap<FName, FUWBigNumber> InternalResourcePool;

	/**
	 * Attempt to spend `Amount` of `Resource`. Routes through the core delegate
	 * `FUWCoreDelegates::OnGivePlayerCurrency` (with a negated int64 amount)
	 * when bound; otherwise debits the internal pool.
	 *
	 * NOTE: very-large BigNumber amounts that exceed INT64_MAX cannot round-trip
	 * through the int64 delegate. In that case we fall back to the internal pool
	 * to preserve correctness — designers wiring high-magnitude economies should
	 * keep funds in the InternalResourcePool or build a BigNumber-aware bridge.
	 */
	bool TrySpendResource(FName Resource, const FUWBigNumber& Amount);

	/** Credit `Amount` to a resource and notify subscribers. */
	void CreditResource(FName Resource, const FUWBigNumber& Amount);

	/** Ensure a runtime state record exists for GeneratorID. */
	FUWGeneratorState& GetOrCreateGeneratorState(FName GeneratorID);

	/** Compute geometric series cost: Base * (Scalar^Owned + ... + Scalar^(Owned+Count-1)). */
	FUWBigNumber ComputeBulkCost(const FUWGeneratorData& Data, int32 OwnedAlready, int32 Count) const;

	/** Compute the multiplier produced by all owned upgrades targeting a given generator. */
	double ComputeUpgradeMultiplier(FName GeneratorID) const;
};
