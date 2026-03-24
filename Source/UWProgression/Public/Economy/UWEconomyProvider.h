// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "GameplayTagContainer.h"
#include "UWEconomyProvider.generated.h"

/** Result of a purchase operation */
UENUM(BlueprintType)
enum class EUWPurchaseResult : uint8
{
	Success,
	InsufficientFunds,
	ItemNotFound,
	ServerError,
	NotAuthorized
};

/** Economy operating mode */
UENUM(BlueprintType)
enum class EUWEconomyMode : uint8
{
	/** All operations are immediate, single-player or testing */
	Local,
	/** Client calls route through server RPCs for authority */
	Networked,
	/** User-supplied provider implementation */
	Custom
};

/** Broadcast when a player's balance changes */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(
	FOnProviderBalanceChanged,
	const FString&, PlayerID,
	FGameplayTag, CurrencyTag,
	int32, NewBalance,
	int32, Delta
);

UINTERFACE(MinimalAPI, Blueprintable)
class UUWEconomyProvider : public UInterface
{
	GENERATED_BODY()
};

/**
 * Interface that abstracts economy operations so the subsystem can delegate
 * to a local, networked, or custom back-end without changing its public API.
 */
class UWPROGRESSION_API IUWEconomyProvider
{
	GENERATED_BODY()

public:
	/**
	 * Add currency to a player's balance.
	 * @param PlayerID    Unique player identifier (e.g. UniqueNetId string)
	 * @param CurrencyTag Gameplay tag identifying the currency
	 * @param Amount      Positive amount to add
	 * @return true if the operation was accepted
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Economy|Provider")
	bool AddCurrency(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount);

	/**
	 * Remove currency from a player's balance.
	 * @return true if the player had sufficient funds and the operation succeeded
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Economy|Provider")
	bool RemoveCurrency(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount);

	/**
	 * Query the current balance for a given currency.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Economy|Provider")
	int32 GetBalance(const FString& PlayerID, FGameplayTag CurrencyTag) const;

	/**
	 * Check whether the player can afford a given amount without modifying state.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Economy|Provider")
	bool CanAfford(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount) const;

	/**
	 * Atomically check funds + deduct + grant item.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Economy|Provider")
	EUWPurchaseResult PurchaseItem(const FString& PlayerID, const FString& ItemID, FGameplayTag CurrencyTag);

	/**
	 * Transfer currency between two players.
	 * @return true if the sender had sufficient funds and both sides updated
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "UW Economy|Provider")
	bool TransferCurrency(const FString& FromPlayerID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount);

	/**
	 * Access the balance-changed delegate so callers can bind.
	 * Implementers should return a reference to their stored delegate.
	 */
	virtual FOnProviderBalanceChanged& GetOnBalanceChanged() = 0;
};
