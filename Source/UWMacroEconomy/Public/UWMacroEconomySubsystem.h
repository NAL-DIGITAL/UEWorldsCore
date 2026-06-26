// Copyright NALWorlds Team. All Rights Reserved.
//
// UWMacroEconomySubsystem — server-authoritative Vic3-style macro market.
// Tracks a single shared market: pops emit demand based on strata needs
// (with substitution), production sources inject supply, prices adjust by
// supply/demand ratio, supply decays through consumption.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWMacroEconomyTypes.h"
#include "UWMacroEconomySubsystem.generated.h"

class UDataTable;
class UUWPopComponent;

UCLASS()
class UWMACROECONOMY_API UUWMacroEconomySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Load good definitions from a DataTable. Rows must be FUWGoodDef. */
	UFUNCTION(BlueprintCallable, Category = "Economy")
	void LoadGoodsFromTable(UDataTable* GoodsTable);

	/** Load strata need definitions from a DataTable. Rows must be FUWStrataNeedDef. */
	UFUNCTION(BlueprintCallable, Category = "Economy")
	void LoadStrataNeedsFromTable(UDataTable* StrataTable);

	/** Pop component registers/unregisters with subsystem. */
	void RegisterPop(UUWPopComponent* PopComp);
	void UnregisterPop(UUWPopComponent* PopComp);

	/** Inject supply for a good (e.g., a farm produced 100 food). */
	UFUNCTION(BlueprintCallable, Category = "Economy")
	void AddSupply(FGameplayTag GoodTag, float Amount);

	/** Query the current market price for a good. Returns BasePrice if unknown. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Economy")
	float GetMarketPrice(FGameplayTag GoodTag) const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Economy")
	float GetSupply(FGameplayTag GoodTag) const;

	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Economy")
	float GetDemand(FGameplayTag GoodTag) const;

	/** Snapshot of all known markets — for UI / save / debugging. */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "Economy")
	void GetMarketSnapshot(TArray<FUWMarketSnapshot>& OutMarkets) const;

	/** Tick interval (real seconds). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
	float TickIntervalSec = 10.0f;

	/** Per-tick supply consumption fraction (0.05 = supply -5% per tick from consumption). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SupplyDecayPerTick = 0.05f;

protected:
	void TickMarket();
	void RecomputeDemand();
	void RecomputePrices();

	/** Server-authority guard. */
	bool IsServerAuthority() const;

private:
	UPROPERTY()
	TMap<FGameplayTag, FUWGoodDef> GoodsRegistry;

	UPROPERTY()
	TMap<FGameplayTag, FUWStrataNeedDef> StrataRegistry;

	UPROPERTY()
	TMap<FGameplayTag, float> Supply;

	UPROPERTY()
	TMap<FGameplayTag, float> Demand;

	UPROPERTY()
	TMap<FGameplayTag, float> Prices;

	UPROPERTY()
	TArray<TWeakObjectPtr<UUWPopComponent>> Pops;

	FTimerHandle TickTimer;

	/** Floor multiplier on BasePrice for clamping. */
	static constexpr float PriceFloorMult = 0.1f;
	/** Ceiling multiplier on BasePrice for clamping. */
	static constexpr float PriceCeilingMult = 100.0f;
};
