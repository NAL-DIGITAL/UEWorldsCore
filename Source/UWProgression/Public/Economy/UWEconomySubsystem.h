// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/IUWModuleSaveable.h"
#include "UWEconomyTypes.h"
#include "Economy/UWEconomyProvider.h"
#include "UWEconomySubsystem.generated.h"

class UUWLocalEconomyProvider;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnCurrencyChanged, FName, CurrencyID, int64, NewAmount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPurchaseCompleted, const FUWTransaction&, Transaction);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPurchaseFailed, const FString&, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTradeOfferReceived, const FUWTradeOffer&, Offer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTradeCompleted, const FUWTradeOffer&, Offer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDailyRewardClaimed, const FUWDailyReward&, Reward);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnShopRefreshed);

/**
 * Economy subsystem - manages currencies, shop, and transactions
 */
UCLASS()
class UWPROGRESSION_API UUWEconomySubsystem : public UGameInstanceSubsystem, public IUWModuleSaveable
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// IUWModuleSaveable interface — enables participation in central UWSaveSubsystem pipeline
	virtual FName GetSaveKey() const override { return FName("Economy"); }
	virtual void WriteSaveData(FMemoryWriter& Ar) override;
	virtual void ReadSaveData(FMemoryReader& Ar) override;

	// --- Currency ---

	// Get currency balance
	UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
	int64 GetCurrencyBalance(FName CurrencyID) const;

	// Get all currency balances
	UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
	TArray<FUWCurrencyBalance> GetAllBalances() const { return CurrencyBalances; }

	/**
	 * Check if the player can afford ANY one of the given prices (OR logic).
	 * Used for items with alternative payment methods (e.g., pay with gold OR gems).
	 * Returns true for empty prices (free item).
	 */
	UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
	bool CanAffordAny(const TArray<FUWPrice>& Prices) const;

	/**
	 * Check if the player can afford ALL of the given prices simultaneously (AND logic).
	 * Used for items with cumulative costs (e.g., costs 100 gold AND 50 gems).
	 * Returns true for empty prices (free item).
	 */
	UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
	bool CanAffordAll(const TArray<FUWPrice>& Prices) const;

	/**
	 * @deprecated Use CanAffordAny() instead. This uses OR logic which may not be what you expect.
	 */
	UFUNCTION(BlueprintCallable, Category = "Economy|Currency", meta = (DeprecatedFunction, DeprecationMessage = "Use CanAffordAny() for OR logic or CanAffordAll() for AND logic"))
	bool CanAfford(const TArray<FUWPrice>& Prices) const;

	// Can afford single price
	UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
	bool CanAffordPrice(const FUWPrice& Price) const;

	// Add currency
	UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
	bool AddCurrency(FName CurrencyID, int64 Amount, EUWTransactionType Reason = EUWTransactionType::Reward);

	// Remove currency
	UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
	bool RemoveCurrency(FName CurrencyID, int64 Amount, EUWTransactionType Reason = EUWTransactionType::Purchase);

	// Get currency definition
	UFUNCTION(BlueprintCallable, Category = "Economy|Currency")
	bool GetCurrencyDefinition(FName CurrencyID, FUWCurrency& OutCurrency) const;

	// --- Shop ---

	// Get shop items
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	TArray<FUWShopItem> GetShopItems() const { return ShopItems; }

	// Get items by category
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	TArray<FUWShopItem> GetShopItemsByCategory(EUWShopCategory Category) const;

	// Get featured items
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	TArray<FUWShopItem> GetFeaturedItems() const;

	// Get shop item by ID
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	bool GetShopItem(const FString& ItemID, FUWShopItem& OutItem) const;

	/**
	 * Register (or refresh) a single rich shop catalog entry at runtime.
	 *
	 * SECURITY: This is a SERVER / registration-time catalog *description* call, NOT a
	 * client-authority purchase or currency mutation. The 2026 economy audit removed
	 * client-callable authority shortcuts (e.g. Server_AddCurrency) because clients
	 * could mint currency. AddShopItem grants nothing and moves no currency — it only
	 * publishes presentation metadata (DisplayName, Thumbnail, Description, advertised
	 * Prices) so UI can enumerate items. Purchasing is still gated by the authoritative
	 * provider (UUWLocalEconomyProvider / UUWNetworkedEconomyProvider) and the existing
	 * CanAfford/RemoveCurrency pipeline, which this method does not touch.
	 *
	 * Idempotent on ItemID: an existing entry with the same ItemID is replaced in place
	 * (price/metadata refresh), never duplicated. Empty ItemID is ignored.
	 */
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	void AddShopItem(const FUWShopItem& Item);

	// Get bundles
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	TArray<FUWShopBundle> GetBundles() const { return ShopBundles; }

	// Get bundle by ID
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	bool GetBundle(const FString& BundleID, FUWShopBundle& OutBundle) const;

	// Purchase shop item
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	bool PurchaseItem(const FString& ItemID, FName PreferredCurrency = NAME_None);

	// Purchase bundle
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	bool PurchaseBundle(const FString& BundleID, FName PreferredCurrency = NAME_None);

	// Check if item is owned
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	bool IsItemOwned(const FString& ItemID) const;

	/**
	 * Authoritative, currency-free grant of item ownership.
	 *
	 * Marks ItemID as owned without going through the shop / purchase pipeline. Use for
	 * entitlements that are NOT bought with in-game currency:
	 *   - starter / default loadout grants given to every player on join,
	 *   - server-side entitlement sync (EOS / backend says "this player owns X"),
	 *   - quest / achievement rewards.
	 *
	 * This is the server-authoritative counterpart to the client-side ownership badge:
	 * code running under HasAuthority can grant an entitlement here, and an authoritative
	 * gate (e.g. UUWLimbComponent::Server_EquipLimb) can then validate it via IsItemOwned.
	 * Idempotent — re-granting an already-owned item is a no-op. Empty ItemID is ignored.
	 */
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	void GrantItemOwnership(const FString& ItemID);

	// Refresh shop (for rotating items)
	UFUNCTION(BlueprintCallable, Category = "Economy|Shop")
	void RefreshShop();

	// --- Transactions ---

	// Get transaction history
	UFUNCTION(BlueprintCallable, Category = "Economy|Transactions")
	TArray<FUWTransaction> GetTransactionHistory(int32 Count = 50) const;

	// Get transactions by type
	UFUNCTION(BlueprintCallable, Category = "Economy|Transactions")
	TArray<FUWTransaction> GetTransactionsByType(EUWTransactionType Type, int32 Count = 50) const;

	// --- Trading ---

	// Create trade offer
	UFUNCTION(BlueprintCallable, Category = "Economy|Trading")
	bool CreateTradeOffer(const FString& ReceiverID, const TArray<FName>& OfferedItems, const TArray<FUWCurrencyBalance>& OfferedCurrency,
		const TArray<FName>& RequestedItems, const TArray<FUWCurrencyBalance>& RequestedCurrency);

	// Accept trade offer
	UFUNCTION(BlueprintCallable, Category = "Economy|Trading")
	bool AcceptTradeOffer(const FString& OfferID);

	// Decline trade offer
	UFUNCTION(BlueprintCallable, Category = "Economy|Trading")
	bool DeclineTradeOffer(const FString& OfferID);

	// Cancel trade offer
	UFUNCTION(BlueprintCallable, Category = "Economy|Trading")
	bool CancelTradeOffer(const FString& OfferID);

	// Get pending trade offers
	UFUNCTION(BlueprintCallable, Category = "Economy|Trading")
	TArray<FUWTradeOffer> GetPendingTradeOffers() const { return PendingTradeOffers; }

	// --- Daily Rewards ---

	// Get current daily reward
	UFUNCTION(BlueprintCallable, Category = "Economy|Daily")
	FUWDailyReward GetCurrentDailyReward() const;

	// Can claim daily reward
	UFUNCTION(BlueprintCallable, Category = "Economy|Daily")
	bool CanClaimDailyReward() const;

	// Claim daily reward
	UFUNCTION(BlueprintCallable, Category = "Economy|Daily")
	bool ClaimDailyReward();

	// Get current streak
	UFUNCTION(BlueprintCallable, Category = "Economy|Daily")
	int32 GetDailyStreak() const { return DailyStreak; }

	// Get time until next daily reward
	UFUNCTION(BlueprintCallable, Category = "Economy|Daily")
	FTimespan GetTimeUntilDailyReset() const;

	// --- Game Passes ---

	// Get game passes for world
	UFUNCTION(BlueprintCallable, Category = "Economy|GamePasses")
	TArray<FUWGamePass> GetGamePassesForWorld(const FString& WorldID) const;

	// Purchase game pass
	UFUNCTION(BlueprintCallable, Category = "Economy|GamePasses")
	bool PurchaseGamePass(const FString& PassID, FName PreferredCurrency = NAME_None);

	// Has game pass
	UFUNCTION(BlueprintCallable, Category = "Economy|GamePasses")
	bool HasGamePass(const FString& PassID) const;

	// Get owned game passes
	UFUNCTION(BlueprintCallable, Category = "Economy|GamePasses")
	TArray<FString> GetOwnedGamePasses() const { return OwnedGamePasses; }

	// --- Subscriptions ---

	// Get subscription tiers
	UFUNCTION(BlueprintCallable, Category = "Economy|Subscription")
	TArray<FUWSubscriptionTier> GetSubscriptionTiers() const { return SubscriptionTiers; }

	// Get current subscription
	UFUNCTION(BlueprintCallable, Category = "Economy|Subscription")
	FName GetCurrentSubscription() const { return CurrentSubscription; }

	// Is subscribed
	UFUNCTION(BlueprintCallable, Category = "Economy|Subscription")
	bool IsSubscribed() const { return !CurrentSubscription.IsNone(); }

	// Has subscription benefit
	UFUNCTION(BlueprintCallable, Category = "Economy|Subscription")
	bool HasSubscriptionBenefit(FGameplayTag Benefit) const;

	// --- Provider ---

	/**
	 * Set a custom economy provider. The subsystem will delegate AddCurrency,
	 * RemoveCurrency, and related operations to the provider when one is set.
	 * Pass nullptr to revert to the built-in local fallback.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Economy|Provider")
	void SetEconomyProvider(TScriptInterface<IUWEconomyProvider> InProvider);

	/** Get the active economy provider (may be nullptr if using fallback). */
	UFUNCTION(BlueprintCallable, Category = "UW Economy|Provider")
	TScriptInterface<IUWEconomyProvider> GetEconomyProvider() const { return EconomyProvider; }

	/** Get current economy mode. */
	UFUNCTION(BlueprintCallable, Category = "UW Economy|Provider")
	EUWEconomyMode GetEconomyMode() const { return EconomyMode; }

	/** Switch economy mode. Creates the appropriate default provider automatically. */
	UFUNCTION(BlueprintCallable, Category = "UW Economy|Provider")
	void SetEconomyMode(EUWEconomyMode NewMode);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Economy|Events")
	FOnCurrencyChanged OnCurrencyChanged;

	UPROPERTY(BlueprintAssignable, Category = "Economy|Events")
	FOnPurchaseCompleted OnPurchaseCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Economy|Events")
	FOnPurchaseFailed OnPurchaseFailed;

	UPROPERTY(BlueprintAssignable, Category = "Economy|Events")
	FOnTradeOfferReceived OnTradeOfferReceived;

	UPROPERTY(BlueprintAssignable, Category = "Economy|Events")
	FOnTradeCompleted OnTradeCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Economy|Events")
	FOnDailyRewardClaimed OnDailyRewardClaimed;

	UPROPERTY(BlueprintAssignable, Category = "Economy|Events")
	FOnShopRefreshed OnShopRefreshed;

protected:
	// --- Provider state ---

	UPROPERTY()
	TScriptInterface<IUWEconomyProvider> EconomyProvider;

	UPROPERTY()
	EUWEconomyMode EconomyMode = EUWEconomyMode::Local;

	/** The default local provider created by the subsystem. Kept alive as a root reference. */
	UPROPERTY()
	TObjectPtr<UUWLocalEconomyProvider> DefaultLocalProvider;

	/** Helper: get the local player ID string used when delegating to a provider. */
	FString GetLocalPlayerID() const;

	// Currency definitions
	UPROPERTY()
	TMap<FName, FUWCurrency> Currencies;

	// Player balances
	UPROPERTY()
	TArray<FUWCurrencyBalance> CurrencyBalances;

	// Shop items
	UPROPERTY()
	TArray<FUWShopItem> ShopItems;

	// Shop bundles
	UPROPERTY()
	TArray<FUWShopBundle> ShopBundles;

	// Owned items
	UPROPERTY()
	TSet<FString> OwnedItems;

	// Transaction history
	UPROPERTY()
	TArray<FUWTransaction> TransactionHistory;

	// Pending trade offers
	UPROPERTY()
	TArray<FUWTradeOffer> PendingTradeOffers;

	// Daily reward data
	UPROPERTY()
	TArray<FUWDailyReward> DailyRewards;

	UPROPERTY()
	int32 DailyStreak = 0;

	UPROPERTY()
	FDateTime LastDailyClaim;

	// Game passes
	UPROPERTY()
	TArray<FUWGamePass> GamePasses;

	UPROPERTY()
	TArray<FString> OwnedGamePasses;

	// Subscription data
	UPROPERTY()
	TArray<FUWSubscriptionTier> SubscriptionTiers;

	UPROPERTY()
	FName CurrentSubscription;

	UPROPERTY()
	FDateTime SubscriptionExpires;

	// --- Daily spend tracking ---

	/** Total amount spent today (all currencies, converted to canonical value). */
	UPROPERTY()
	float TotalSpentToday = 0.0f;

	/** Date of the last spend-tracking reset. Compared by calendar day. */
	UPROPERTY()
	FDateTime LastSpendResetDate;

	/** Maximum number of transactions to keep in history. */
	static constexpr int32 MaxTransactionHistory = 1000;

	/**
	 * Check whether spending Amount would exceed the daily limit.
	 * Resets the counter if a new calendar day has started.
	 * Returns true if the spend is allowed, false otherwise.
	 */
	bool CheckDailySpendLimit(float Amount);

	/** Record the spend after a successful purchase. Call AFTER CheckDailySpendLimit succeeds. */
	void RecordDailySpend(float Amount);

	// Initialize default currencies
	void InitializeCurrencies();

	// Initialize shop
	void InitializeShop();

	// Initialize daily rewards
	void InitializeDailyRewards();

	// Initialize subscriptions
	void InitializeSubscriptions();

	// Record transaction
	void RecordTransaction(EUWTransactionType Type, const FString& ItemID, const TArray<FUWCurrencyBalance>& Changes);

	// Get/set balance helper
	FUWCurrencyBalance* FindBalance(FName CurrencyID);
	const FUWCurrencyBalance* FindBalance(FName CurrencyID) const;

	// Grant item to player
	void GrantItem(const FUWShopItem& Item);

	// Load/save data
	void LoadData();
	void SaveData();
};
