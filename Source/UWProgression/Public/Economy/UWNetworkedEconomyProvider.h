// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Economy/UWEconomyProvider.h"
#include "UWNetworkedEconomyProvider.generated.h"

/** A pending economy transaction awaiting server confirmation */
USTRUCT()
struct FUWPendingEconomyTransaction
{
	GENERATED_BODY()

	/** Unique ID for deduplication */
	UPROPERTY()
	FString TransactionID;

	UPROPERTY()
	FString PlayerID;

	UPROPERTY()
	FGameplayTag CurrencyTag;

	UPROPERTY()
	int32 Amount = 0;

	UPROPERTY()
	FString ItemID;

	/** Timestamp for timeout detection */
	UPROPERTY()
	double SubmitTime = 0.0;
};

/**
 * Replicated per-player currency entry used for client replication.
 * Kept as a struct so it can live inside a replicated TArray.
 */
USTRUCT()
struct FUWReplicatedBalance
{
	GENERATED_BODY()

	UPROPERTY()
	FString PlayerID;

	UPROPERTY()
	FGameplayTag CurrencyTag;

	UPROPERTY()
	int32 Amount = 0;
};

/**
 * Networked economy provider — an ActorComponent that routes all mutations
 * through Server RPCs so the server remains authoritative.
 *
 * Attach this component to a replicated actor (e.g. GameState or a dedicated
 * EconomyManager actor). The server owns the canonical balances; clients
 * receive updates via Client multicast RPCs.
 *
 * Usage:
 *   1. Spawn or place an actor with this component on it.
 *   2. Call SetEconomyProvider on UWEconomySubsystem with this component.
 *   3. All subsystem currency operations now route through the server.
 *
 * Transaction deduplication: each request gets a GUID. The server tracks
 * recently processed IDs to reject duplicates from retries/packet replay.
 */
UCLASS(ClassGroup = "Economy", meta = (BlueprintSpawnableComponent))
class UWPROGRESSION_API UUWNetworkedEconomyProvider : public UActorComponent, public IUWEconomyProvider
{
	GENERATED_BODY()

public:
	UUWNetworkedEconomyProvider();

	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- IUWEconomyProvider ---

	virtual bool AddCurrency_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount) override;
	virtual bool RemoveCurrency_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount) override;
	virtual int32 GetBalance_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag) const override;
	virtual bool CanAfford_Implementation(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount) const override;
	virtual EUWPurchaseResult PurchaseItem_Implementation(const FString& PlayerID, const FString& ItemID, FGameplayTag CurrencyTag) override;
	virtual bool TransferCurrency_Implementation(const FString& FromPlayerID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount) override;
	virtual FOnProviderBalanceChanged& GetOnBalanceChanged() override { return OnBalanceChanged; }

	/** How long (seconds) before a pending transaction times out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Economy|Network")
	float TransactionTimeoutSeconds = 10.0f;

	/** Maximum number of processed transaction IDs kept for deduplication. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Economy|Network")
	int32 MaxDeduplicationHistory = 512;

protected:
	// ------------------------------------------------------------------
	// Server RPCs — called by clients, executed on server
	// ------------------------------------------------------------------

	UFUNCTION(Server, Reliable)
	void Server_AddCurrency(const FString& TransactionID, const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount);

	UFUNCTION(Server, Reliable)
	void Server_RemoveCurrency(const FString& TransactionID, const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount);

	UFUNCTION(Server, Reliable)
	void Server_PurchaseItem(const FString& TransactionID, const FString& PlayerID, const FString& ItemID, FGameplayTag CurrencyTag);

	UFUNCTION(Server, Reliable)
	void Server_TransferCurrency(const FString& TransactionID, const FString& FromPlayerID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount);

	// ------------------------------------------------------------------
	// Client multicast — server broadcasts balance updates
	// ------------------------------------------------------------------

	UFUNCTION(NetMulticast, Reliable)
	void Client_OnBalanceUpdated(const FString& PlayerID, FGameplayTag CurrencyTag, int32 NewBalance, int32 Delta);

	UFUNCTION(NetMulticast, Reliable)
	void Client_OnPurchaseResult(const FString& TransactionID, EUWPurchaseResult Result);

	// ------------------------------------------------------------------
	// Replicated state
	// ------------------------------------------------------------------

	/** Authoritative balances replicated to all clients */
	UPROPERTY(ReplicatedUsing = OnRep_Balances)
	TArray<FUWReplicatedBalance> ReplicatedBalances;

	UFUNCTION()
	void OnRep_Balances();

	// ------------------------------------------------------------------
	// Server-side authoritative storage
	// ------------------------------------------------------------------

	/** Server-only canonical balances: PlayerID -> (CurrencyTag -> Amount) */
	TMap<FString, TMap<FGameplayTag, int32>> AuthoritativeBalances;

	/** Currency caps (server-side): CurrencyTag -> MaxAmount (0 = unlimited) */
	TMap<FGameplayTag, int32> CurrencyCaps;

	/** Simple item registry on server: ItemID -> (CurrencyTag, Price) */
	TMap<FString, TPair<FGameplayTag, int32>> ShopItemRegistry;

	/** Recently processed transaction IDs for deduplication */
	TArray<FString> ProcessedTransactions;

	/** Pending transactions (client-side, awaiting server confirmation) */
	TArray<FUWPendingEconomyTransaction> PendingTransactions;

	/** Balance change delegate */
	UPROPERTY(BlueprintAssignable, Category = "UW Economy|Events")
	FOnProviderBalanceChanged OnBalanceChanged;

	// ------------------------------------------------------------------
	// Public configuration (call on server before gameplay begins)
	// ------------------------------------------------------------------
public:
	/** Register a currency cap on the server. Call during initialization. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW Economy|Network")
	void RegisterCurrency(FGameplayTag CurrencyTag, int32 MaxAmount = 0);

	/** Set a player's initial balance on the server and replicate. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW Economy|Network")
	void SetBalance(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount);

	/** Register a purchasable item on the server. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW Economy|Network")
	void RegisterShopItem(const FString& ItemID, FGameplayTag CurrencyTag, int32 Price);

private:
	// ------------------------------------------------------------------
	// Server-side helpers
	// ------------------------------------------------------------------

	/** Check if a transaction was already processed. */
	bool IsTransactionProcessed(const FString& TransactionID) const;

	/** Mark a transaction as processed. */
	void MarkTransactionProcessed(const FString& TransactionID);

	/** Get or create the authoritative balance map for a player. */
	TMap<FGameplayTag, int32>& GetOrCreateAuthBalance(const FString& PlayerID);

	/** Read a balance from authoritative storage. */
	int32 ReadAuthBalance(const FString& PlayerID, FGameplayTag CurrencyTag) const;

	/** Write a balance to authoritative storage and sync to ReplicatedBalances. */
	void WriteAuthBalance(const FString& PlayerID, FGameplayTag CurrencyTag, int32 NewAmount);

	/** Sync a single entry from AuthoritativeBalances → ReplicatedBalances TArray. */
	void SyncReplicatedEntry(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount);

	/** Generate a new unique transaction ID. */
	static FString MakeTransactionID();

	/** Submit a pending transaction (client-side bookkeeping). */
	void AddPendingTransaction(const FString& TransactionID, const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount, const FString& ItemID = FString());

	/** Remove a pending transaction by ID (on confirmation). */
	void RemovePendingTransaction(const FString& TransactionID);
};
