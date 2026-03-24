// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "GameplayTagContainer.h"
#include "Economy/UWEconomyProvider.h"
#include "UWLocalEconomyProvider.generated.h"

/**
 * Local (in-process) economy provider.
 * Stores per-player balances in memory with immediate operations.
 * Suitable for single-player, offline play, and automated testing.
 */
UCLASS(BlueprintType)
class UWPROGRESSION_API UUWLocalEconomyProvider : public UObject, public IUWEconomyProvider
{
	GENERATED_BODY()

public:
	UUWLocalEconomyProvider();

	// --- IUWEconomyProvider ---

	virtual bool AddCurrency_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount) override;
	virtual bool RemoveCurrency_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount) override;
	virtual int32 GetBalance_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag) const override;
	virtual bool CanAfford_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount) const override;
	virtual EUWPurchaseResult PurchaseItem_Implementation(const FString& PlayerID, const FString& ItemID, FGameplayTag CurrencyTag) override;
	virtual bool TransferCurrency_Implementation(const FString& FromPlayerID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount) override;
	virtual FOnProviderBalanceChanged& GetOnBalanceChanged() override { return OnBalanceChanged; }

	// --- Configuration ---

	/** Register a currency with an optional cap (0 = unlimited). Must be called before operations on that currency. */
	UFUNCTION(BlueprintCallable, Category = "UW Economy|Local")
	void RegisterCurrency(FGameplayTag CurrencyTag, int32 MaxAmount = 0);

	/** Set initial balance for a player/currency pair. Creates the entry if needed. */
	UFUNCTION(BlueprintCallable, Category = "UW Economy|Local")
	void SetBalance(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount);

	/** Register a shop item that PurchaseItem can look up. Price is in the given currency. */
	UFUNCTION(BlueprintCallable, Category = "UW Economy|Local")
	void RegisterShopItem(const FString& ItemID, FGameplayTag CurrencyTag, int32 Price);

	/** Clear all data (useful for tests). */
	UFUNCTION(BlueprintCallable, Category = "UW Economy|Local")
	void ResetAll();

protected:
	/** Per-player balance storage: PlayerID -> (CurrencyTag -> Amount) */
	TMap<FString, TMap<FGameplayTag, int32>> PlayerBalances;

	/** Currency caps: CurrencyTag -> MaxAmount (0 = unlimited) */
	TMap<FGameplayTag, int32> CurrencyCaps;

	/** Simple item registry: ItemID -> (CurrencyTag, Price) */
	TMap<FString, TPair<FGameplayTag, int32>> ShopItemRegistry;

	/** Delegate broadcast on any balance change */
	UPROPERTY(BlueprintAssignable, Category = "UW Economy|Events")
	FOnProviderBalanceChanged OnBalanceChanged;

private:
	/** Get or create the balance map for a player. */
	TMap<FGameplayTag, int32>& GetOrCreatePlayerMap(const FString& PlayerID);

	/** Get balance map for a player (const). Returns nullptr if player has no entries. */
	const TMap<FGameplayTag, int32>* FindPlayerMap(const FString& PlayerID) const;
};
