// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Marketplace/UWMarketplaceTypes.h"
#include "UWMarketplaceSubsystem.generated.h"

class UUWEconomySubsystem;

// --- Delegates ---

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMarketListingCreated, const FUWMarketListing&, Listing);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMarketListingSold, const FUWMarketListing&, Listing, const FUniqueNetIdRepl&, BuyerID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMarketListingCancelled, const FGuid&, ListingID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMarketListingExpired, const FGuid&, ListingID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnMarketBidPlaced, const FGuid&, ListingID, const FUniqueNetIdRepl&, BidderID, int64, Amount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnMarketAuctionFinalized, const FGuid&, ListingID, bool, bHadBidder);

/**
 * Marketplace / Auction House subsystem.
 *
 * Manages player-to-player item listings (fixed-price and auction),
 * tag-based search, price history, and fee collection.
 * Currency operations are delegated to UUWEconomySubsystem.
 */
UCLASS()
class UWPROGRESSION_API UUWMarketplaceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Convenience getter. */
	static UUWMarketplaceSubsystem* Get(const UGameInstance* GameInstance);

	// ====================================================================
	// Listing Management
	// ====================================================================

	/**
	 * Create a new marketplace listing.
	 * @param Listing  Listing data (ListingID, CreatedAt, ExpiresAt populated automatically).
	 * @return The generated listing ID, or an invalid FGuid on failure.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|Listings")
	FGuid CreateListing(UPARAM(ref) FUWMarketListing& Listing);

	/**
	 * Cancel an active listing. Only the original seller may cancel.
	 * For auctions with bids the current bidder is refunded automatically.
	 * @return true if the listing was found, active, and owned by the requester.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|Listings")
	bool CancelListing(const FGuid& ListingID, const FUniqueNetIdRepl& Requester);

	/**
	 * Look up a listing by ID.
	 * @return Pointer to the listing, or nullptr if not found.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|Listings")
	bool GetListing(const FGuid& ListingID, FUWMarketListing& OutListing) const;

	/**
	 * Get all listings created by a specific seller.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|Listings")
	TArray<FUWMarketListing> GetPlayerListings(const FUniqueNetIdRepl& SellerID) const;

	// ====================================================================
	// Buying (Fixed-Price)
	// ====================================================================

	/**
	 * Purchase a fixed-price listing.
	 * Checks: listing active, buyer has funds, transfers currency (minus fee) to seller,
	 * records price history, marks listing as Sold.
	 * @return true on success.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|Buy")
	bool BuyListing(const FGuid& ListingID, const FUniqueNetIdRepl& BuyerID);

	// ====================================================================
	// Auction
	// ====================================================================

	/**
	 * Place a bid on an auction listing.
	 * Bid must exceed CurrentBid + MinBidIncrement.
	 * Previous bidder is automatically refunded.
	 * @return true if bid was accepted.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|Auction")
	bool PlaceBid(const FGuid& ListingID, const FUniqueNetIdRepl& BidderID, int64 BidAmount);

	/**
	 * Finalize an expired auction.
	 * If there is a winning bidder: transfer item + currency (minus fee).
	 * If no bidder: return item to seller, mark listing Expired.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|Auction")
	void FinalizeAuction(const FGuid& ListingID);

	// ====================================================================
	// Search
	// ====================================================================

	/**
	 * Search active listings with filters, sorting, and pagination.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|Search")
	FUWMarketSearchResult SearchListings(const FUWMarketSearchQuery& Query) const;

	// ====================================================================
	// Price History
	// ====================================================================

	/** Get recent sale history for an item. */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|History")
	TArray<FUWPriceHistoryEntry> GetPriceHistory(FName ItemID, int32 MaxEntries = 50) const;

	/** Get the average sale price over a time window. Returns 0 if no sales. */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|History")
	int64 GetAveragePrice(FName ItemID, float TimeWindowHours = 24.0f) const;

	// ====================================================================
	// Fees
	// ====================================================================

	/** Marketplace fee percentage taken from the seller on each sale. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Fees", meta = (ClampMin = "0", ClampMax = "100"))
	float MarketplaceFeePercent = 5.0f;

	/** Calculate the absolute fee for a given price. */
	UFUNCTION(BlueprintCallable, Category = "UW Marketplace|Fees")
	int64 CalculateFee(int64 Price) const;

	// ====================================================================
	// Configuration
	// ====================================================================

	/** Default listing duration in seconds (86400 = 24 hours). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Config", meta = (ClampMin = "60"))
	float DefaultListingDuration = 86400.0f;

	/** Minimum bid increment above the current bid for auctions. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Config", meta = (ClampMin = "1"))
	int64 MinBidIncrement = 1;

	/** Maximum number of price history entries kept per item. Oldest entries are dropped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Config", meta = (ClampMin = "10"))
	int32 MaxPriceHistoryPerItem = 200;

	// ====================================================================
	// Events
	// ====================================================================

	UPROPERTY(BlueprintAssignable, Category = "UW Marketplace|Events")
	FOnMarketListingCreated OnListingCreated;

	UPROPERTY(BlueprintAssignable, Category = "UW Marketplace|Events")
	FOnMarketListingSold OnListingSold;

	UPROPERTY(BlueprintAssignable, Category = "UW Marketplace|Events")
	FOnMarketListingCancelled OnListingCancelled;

	UPROPERTY(BlueprintAssignable, Category = "UW Marketplace|Events")
	FOnMarketListingExpired OnListingExpired;

	UPROPERTY(BlueprintAssignable, Category = "UW Marketplace|Events")
	FOnMarketBidPlaced OnBidPlaced;

	UPROPERTY(BlueprintAssignable, Category = "UW Marketplace|Events")
	FOnMarketAuctionFinalized OnAuctionFinalized;

protected:
	// ====================================================================
	// Internal State
	// ====================================================================

	/** All listings indexed by GUID. */
	UPROPERTY()
	TMap<FGuid, FUWMarketListing> ActiveListings;

	/** Price history per item ID. */
	TMap<FName, TArray<FUWPriceHistoryEntry>> PriceHistory;

	/** Cached pointer to the economy subsystem. */
	UPROPERTY()
	TObjectPtr<UUWEconomySubsystem> EconomySubsystem;

	/** Timer handle for periodic expiration checks. */
	FTimerHandle ExpirationTimerHandle;

	// ====================================================================
	// Internal Helpers
	// ====================================================================

	/** Record a completed sale in the price history. */
	void RecordSale(FName ItemID, int64 Price, int32 Quantity);

	/** Check all listings for expiration. Called on a timer. */
	void CheckExpiredListings();

	/** Internal: find a mutable listing pointer by ID. */
	FUWMarketListing* FindListing(const FGuid& ListingID);
	const FUWMarketListing* FindListing(const FGuid& ListingID) const;

	/** Compare two UniqueNetIds for equality. */
	static bool AreNetIdsEqual(const FUniqueNetIdRepl& A, const FUniqueNetIdRepl& B);
};
