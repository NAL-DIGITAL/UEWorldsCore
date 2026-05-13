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

	// SECURITY: Server_* RPCs no longer accept a PlayerID parameter from the client.
	// The server resolves the calling player's identity from its owning connection.
	// Each RPC also has _Validate that bounds Amount and rejects empty Currency/TxIDs.
	// Client_OnBalanceUpdated is now Client (owner-only) instead of NetMulticast so we
	// don't broadcast every player's balance to every other client.
	//
	// SECURITY: Server_AddCurrency has been INTENTIONALLY REMOVED.
	// Currency credits MUST originate from server-side game logic (quest reward,
	// shop refund, admin grant, etc.) — there is no legitimate reason for a client
	// to ask the server to credit its own account. Any caller wishing to add
	// currency on the server should use the IUWEconomyProvider AddCurrency path
	// directly (HasAuthority == true) which routes through TryMarkTransactionProcessed.

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_RemoveCurrency(const FString& TransactionID, FGameplayTag CurrencyTag, int32 Amount);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_PurchaseItem(const FString& TransactionID, const FString& ItemID, FGameplayTag CurrencyTag);

	UFUNCTION(Server, Reliable, WithValidation)
	void Server_TransferCurrency(const FString& TransactionID, const FString& ToPlayerID, FGameplayTag CurrencyTag, int32 Amount);

	// ------------------------------------------------------------------
	// Client (owner-only) — server pushes balance updates to a single client
	// ------------------------------------------------------------------

	UFUNCTION(Client, Reliable)
	void Client_OnBalanceUpdated(const FString& PlayerID, FGameplayTag CurrencyTag, int32 NewBalance, int32 Delta);

	UFUNCTION(Client, Reliable)
	void Client_OnPurchaseResult(const FString& TransactionID, EUWPurchaseResult Result);

	/** Notify the owning client that a previously-submitted transaction failed
	 *  validation on the server so the client can roll back its optimistic UI.
	 *  Unreliable: if it's dropped, the pending entry will eventually time out
	 *  client-side via TransactionTimeoutSeconds. */
	UFUNCTION(Client, Unreliable)
	void Client_OnTransactionRejected(const FString& TransactionID);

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

	/** Atomically mark a transaction as processed only if not seen before.
	 *  Returns true if this call inserted the ID (i.e. it wasn't already processed),
	 *  false if the ID was already in the set. Eliminates the TOCTOU window between
	 *  IsTransactionProcessed and MarkTransactionProcessed. */
	bool TryMarkTransactionProcessed(const FString& TransactionID);

	/** Resolve the calling client's stable PlayerID for an incoming Server_* RPC.
	 *  Falls back to owning connection's PlayerState UniqueNetID. Returns empty string
	 *  if no PC is bound (which means we should reject the request). */
	FString ResolveCallerPlayerID() const;

	/** Save processed-transaction history to persistent storage (USaveGame slot). */
	void PersistProcessedTransactions() const;

	/** Schedule a debounced persist — coalesces a burst of transactions into one disk write. */
	void RequestPersist();

	/** Internal: actually run the persist (called by the debounce timer). */
	void RunDebouncedPersist();

	/** Timer handle for the persist debounce. 1-second window resets on each new tx. */
	FTimerHandle PersistDebounceTimer;

	/** Load processed-transaction history from persistent storage. */
	void LoadProcessedTransactions();

	/** Fast O(1) duplicate lookup; mirrored by ProcessedTransactions array. */
	TSet<FString> ProcessedTxSet;

	/** Get or create the authoritative balance map for a player. */
	TMap<FGameplayTag, int32>& GetOrCreateAuthBalance(const FString& PlayerID);

	/** Read a balance from authoritative storage. */
	int32 ReadAuthBalance(const FString& PlayerID, FGameplayTag CurrencyTag) const;

	/** Write a balance to authoritative storage and sync to ReplicatedBalances. */
	void WriteAuthBalance(const FString& PlayerID, FGameplayTag CurrencyTag, int32 NewAmount);

	/** Sync a single entry from AuthoritativeBalances → ReplicatedBalances TArray. */
	void SyncReplicatedEntry(const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount);

	/** Generate a new unique transaction ID.
	 *  On the server, returns a real FGuid (the authoritative TxID used for dedup).
	 *  On a client, returns a TEMPORARY placeholder used only for local bookkeeping
	 *  of the pending transaction — the server MUST mint its own FGuid on receipt
	 *  and use that as the dedup key. Trusting a client-supplied TxID for dedup
	 *  would let a malicious client replay other players' transactions.
	 *  Non-static because the choice depends on this->GetOwner()->HasAuthority(). */
	FString MakeTransactionID() const;

	/** Submit a pending transaction (client-side bookkeeping). */
	void AddPendingTransaction(const FString& TransactionID, const FString& PlayerID, FGameplayTag CurrencyTag, int32 Amount, const FString& ItemID = FString());

	/** Remove a pending transaction by ID (on confirmation). */
	void RemovePendingTransaction(const FString& TransactionID);
};
