// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GameFramework/OnlineReplStructs.h"
#include "UWMarketplaceTypes.generated.h"

/**
 * State of a marketplace listing
 */
UENUM(BlueprintType)
enum class EUWListingState : uint8
{
	/** Listing is live and available for purchase/bidding */
	Active,
	/** Listing was successfully sold */
	Sold,
	/** Listing was cancelled by the seller */
	Cancelled,
	/** Listing expired without a sale */
	Expired
};

/**
 * Type of marketplace listing
 */
UENUM(BlueprintType)
enum class EUWListingType : uint8
{
	/** Sold at a fixed price */
	FixedPrice,
	/** Auction with timed bidding */
	Auction
};

/**
 * Sort order for marketplace searches
 */
UENUM(BlueprintType)
enum class EUWMarketSortBy : uint8
{
	/** Cheapest first */
	PriceAsc,
	/** Most expensive first */
	PriceDesc,
	/** Most recently listed */
	Newest,
	/** Ending soonest (auctions) */
	Ending,
	/** Most bids first (auctions) */
	MostBids
};

/**
 * A single marketplace listing — fixed price or auction
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWMarketListing
{
	GENERATED_BODY()

	/** Unique listing identifier */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FGuid ListingID;

	/** Seller's unique net ID */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FUniqueNetIdRepl SellerID;

	/** Seller display name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FString SellerName;

	/** Item identifier (maps to inventory/economy item ID) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FName ItemID;

	/** Localized item name for display */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FText ItemName;

	/** Tags for search and filtering */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FGameplayTagContainer ItemTags;

	/** Number of items in this listing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing", meta = (ClampMin = "1"))
	int32 Quantity = 1;

	/** Whether this is a fixed price sale or auction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	EUWListingType ListingType = EUWListingType::FixedPrice;

	/** Fixed price, or starting bid for auctions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing", meta = (ClampMin = "1"))
	int64 Price = 0;

	/** Currency used for this listing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FName CurrencyID;

	/** Current highest bid (auctions only) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	int64 CurrentBid = 0;

	/** Number of bids placed (auctions only) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	int32 BidCount = 0;

	/** Current highest bidder (auctions only) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FUniqueNetIdRepl CurrentBidder;

	/** Current state of the listing */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	EUWListingState State = EUWListingState::Active;

	/** When the listing was created */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FDateTime CreatedAt;

	/** When the listing expires */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FDateTime ExpiresAt;

	/** Optional description from the seller */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	FText Description;

	/** Item thumbnail */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Listing")
	TSoftObjectPtr<UTexture2D> Icon;

	FUWMarketListing()
		: CreatedAt(FDateTime::Now())
		, ExpiresAt(FDateTime::Now() + FTimespan::FromHours(24))
	{
		ListingID = FGuid::NewGuid();
	}
};

/**
 * Query parameters for searching the marketplace
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWMarketSearchQuery
{
	GENERATED_BODY()

	/** Partial text match on item name */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search")
	FString SearchText;

	/** Required tags — listing must have ALL of these */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search")
	FGameplayTagContainer FilterTags;

	/** Minimum price filter (0 = no minimum) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search", meta = (ClampMin = "0"))
	int64 MinPrice = 0;

	/** Maximum price filter (0 = no maximum) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search", meta = (ClampMin = "0"))
	int64 MaxPrice = 0;

	/** Filter by currency (NAME_None = any) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search")
	FName CurrencyID;

	/** Filter by listing type (-1/unset = any) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search")
	EUWListingType ListingType = EUWListingType::FixedPrice;

	/** Whether to filter by listing type at all */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search")
	bool bFilterByListingType = false;

	/** Sort order */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search")
	EUWMarketSortBy SortBy = EUWMarketSortBy::Newest;

	/** Page index (0-based) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search", meta = (ClampMin = "0"))
	int32 PageIndex = 0;

	/** Results per page */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search", meta = (ClampMin = "1", ClampMax = "100"))
	int32 PageSize = 20;
};

/**
 * Paginated search result from the marketplace
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWMarketSearchResult
{
	GENERATED_BODY()

	/** Listings matching the query for this page */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search")
	TArray<FUWMarketListing> Listings;

	/** Total number of results across all pages */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search")
	int32 TotalResults = 0;

	/** Current page index */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|Search")
	int32 PageIndex = 0;
};

/**
 * Historical record of a completed sale
 */
USTRUCT(BlueprintType)
struct UWPROGRESSION_API FUWPriceHistoryEntry
{
	GENERATED_BODY()

	/** Item that was sold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|History")
	FName ItemID;

	/** Sale price */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|History")
	int64 Price = 0;

	/** When the sale occurred */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|History")
	FDateTime Timestamp;

	/** Quantity sold */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Marketplace|History")
	int32 Quantity = 1;

	FUWPriceHistoryEntry()
		: Timestamp(FDateTime::Now())
	{
	}
};
