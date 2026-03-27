// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWWorldsTypes.generated.h"

/**
 * Shared data types mirroring worlds-service API responses.
 * All field names follow UE PascalCase convention; JSON parsing
 * handles the snake_case <-> PascalCase mapping explicitly.
 */

// ========== World Types ==========

/**
 * Summary information for a world, matching WorldSummary from worlds-service.
 * Used in list/search results and discovery feeds.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWWorldSummary
{
	GENERATED_BODY()

	/** World UUID as string */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString WorldId;

	/** URL-friendly slug */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString Slug;

	/** Display name */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString Name;

	/** Full description (only in detail response) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString Description;

	/** Short description for cards/lists */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString ShortDescription;

	/** Creator's user ID (numeric) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 CreatorId = 0;

	/** Thumbnail image URL */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString ThumbnailUrl;

	/** Average user rating (0-5) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	float AverageRating = 0.f;

	/** Number of ratings */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 RatingCount = 0;

	/** Genre tags (e.g. "action", "puzzle") */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	TArray<FString> GenreTags;

	/** Total number of play sessions */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 TotalPlays = 0;

	/** Total download count */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 TotalDownloads = 0;

	/** Visibility: public, unlisted, private, friends */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString Visibility;

	/** Publication status: draft, published, under_review */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString Status;

	/** Content rating: everyone, teen, mature */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString ContentRating;

	/** ISO 8601 creation timestamp */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString CreatedAt;

	// -- Detail-only fields (empty in summary responses) --

	/** Required modules list */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	TArray<FString> RequiredModules;

	/** Verification tier */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	FString VerificationTier;

	/** Whether the world contains native code */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	bool bHasNativeCode = false;

	/** Max concurrent players */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 PlayerCapacity = 0;

	/** Featured ranking (0 = not featured) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 FeaturedRank = 0;

	/** Content warning strings */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	TArray<FString> ContentWarnings;

	/** Play count in the last 7 days */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 PlaysLast7d = 0;

	/** Play count in the last 30 days */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 PlaysLast30d = 0;
};

/**
 * Query parameters for searching/filtering worlds.
 * Maps to the list_worlds_endpoint query params.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWWorldQuery
{
	GENERATED_BODY()

	/** Free-text search */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	FString SearchText;

	/** Filter by genre tag */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	FString Genre;

	/** Sort field: created_at, average_rating, total_plays, etc. */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	FString SortBy = TEXT("created_at");

	/** Sort descending (true) or ascending (false) */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	bool bDescending = true;

	/** Page number (1-based) */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	int32 Page = 1;

	/** Results per page (1-100) */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	int32 PerPage = 20;

	/** Filter by content rating */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	FString ContentRating;

	/** Filter by visibility (default: public) */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	FString Visibility = TEXT("public");

	/** Only show featured worlds */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	bool bFeaturedOnly = false;

	/** Filter tags (comma-separated or array) */
	UPROPERTY(BlueprintReadWrite, Category = "UW|Worlds")
	TArray<FString> Tags;
};

/**
 * Paginated response wrapper for world listings.
 * Matches PaginatedResponse[WorldSummary] from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWPaginatedWorlds
{
	GENERATED_BODY()

	/** World entries on this page */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	TArray<FUWWorldSummary> Items;

	/** Total matching worlds across all pages */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 Total = 0;

	/** Current page number */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 Page = 1;

	/** Results per page */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 PerPage = 20;

	/** Total number of pages */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Worlds")
	int32 Pages = 0;

	/** Convenience: are there more pages after this one? */
	bool HasMore() const { return Page < Pages; }
};

// ========== Economy Types ==========

/**
 * Currency balance for a single currency type.
 * Matches CurrencyBalanceSchema from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWCurrencyBalanceInfo
{
	GENERATED_BODY()

	/** Currency identifier (e.g. "soft", "hard", "premium") */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString CurrencyId;

	/** Current balance amount */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 Amount = 0;

	/** Total earned over account lifetime */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 LifetimeEarned = 0;

	/** Total spent over account lifetime */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 LifetimeSpent = 0;
};

/**
 * Price option within a shop item (can have multiple currencies).
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWPriceOption
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString CurrencyId;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 Amount = 0;

	/** Original amount before sale (0 = no sale) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 OriginalAmount = 0;
};

/**
 * Shop item information.
 * Matches ShopItemSchema from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWShopItemInfo
{
	GENERATED_BODY()

	/** Internal item identifier */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString ItemId;

	/** User-facing display name */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString DisplayName;

	/** Item description */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString Description;

	/** Category grouping (e.g. "skins", "emotes", "tools") */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString Category;

	/** Price options (multiple currencies supported) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	TArray<FUWPriceOption> Prices;

	/** The item ID that gets granted on purchase (may differ from ItemId) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString GrantedItemId;

	/** Type of the granted item */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString GrantedItemType;

	/** Whether supply is limited */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	bool bIsLimited = false;

	/** Remaining stock (-1 = unlimited) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 StockRemaining = -1;

	/** Minimum player level required to purchase */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 RequiredLevel = 0;

	/** Categorization/filter tags */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	TArray<FString> Tags;

	/** Whether this item is currently featured */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	bool bIsFeatured = false;

	/** Whether this item is available for purchase */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	bool bIsActive = true;
};

/**
 * Purchase result after buying a shop item.
 * Matches PurchaseResponse from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWPurchaseResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString TransactionId;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString ItemId;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 Cost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString CurrencyId;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 NewBalance = 0;
};

/**
 * Daily reward claim result.
 * Matches DailyRewardClaimResponse from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWDailyRewardInfo
{
	GENERATED_BODY()

	/** Current day number in reward cycle */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 DayNumber = 0;

	/** Consecutive login streak */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 Streak = 0;

	/** Rewards granted (list of {currency_id, amount} dicts) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	TArray<FUWPriceOption> Rewards;
};

/**
 * Daily reward status check.
 * Matches DailyRewardStatus from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWDailyRewardStatus
{
	GENERATED_BODY()

	/** Whether the reward has already been claimed today */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	bool bClaimedToday = false;

	/** Current consecutive login streak */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 CurrentStreak = 0;

	/** The next reward day number */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	int32 NextRewardDay = 0;

	/** Date of last claim (ISO format, empty if never claimed) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Economy")
	FString LastClaimDate;
};

// ========== Leaderboard Types ==========

/**
 * Single leaderboard entry with rank and score.
 * Matches LeaderboardEntryResponse from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWLeaderboardEntryInfo
{
	GENERATED_BODY()

	/** Position on the leaderboard (1-based) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	int32 Rank = 0;

	/** Player UUID as string */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	FString PlayerId;

	/** Player display name */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	FString PlayerName;

	/** Numeric score value */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	float Score = 0.f;

	/** ISO 8601 timestamp of score submission */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	FString CreatedAt;
};

/**
 * Full leaderboard response with entries and metadata.
 * Matches LeaderboardResponse from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWLeaderboardData
{
	GENERATED_BODY()

	/** World this leaderboard belongs to */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	FString WorldId;

	/** Board name (e.g. "kills", "time", "score") */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	FString LeaderboardName;

	/** Period filter applied (all_time, daily, weekly, monthly) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	FString Period;

	/** Ranked entries */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	TArray<FUWLeaderboardEntryInfo> Entries;

	/** Total number of entries on this board */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	int32 TotalEntries = 0;

	/** Requesting player's own rank (-1 if not present) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboards")
	int32 PlayerRank = -1;
};

// ========== Rating Types ==========

/**
 * Individual rating/review for a world.
 * Matches RatingSchema from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWRatingInfo
{
	GENERATED_BODY()

	/** Rating UUID */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	FString RatingId;

	/** World UUID */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	FString WorldId;

	/** User ID (numeric) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	int32 UserId = 0;

	/** Score (1-5) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	int32 Score = 0;

	/** Optional review text */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	FString Review;

	/** ISO 8601 creation timestamp */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	FString CreatedAt;

	/** ISO 8601 last-update timestamp */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	FString UpdatedAt;
};

/**
 * Paginated ratings response.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWPaginatedRatings
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	TArray<FUWRatingInfo> Items;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	int32 Total = 0;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	int32 Page = 1;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	int32 PerPage = 20;

	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	int32 Pages = 0;
};

/**
 * Aggregate rating statistics for a world.
 * Matches RatingAggregate from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWRatingAggregate
{
	GENERATED_BODY()

	/** Average score across all ratings */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	float Average = 0.f;

	/** Total number of ratings */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	int32 Count = 0;

	/** Distribution: how many 1-star, 2-star, etc. (index 0=1star .. 4=5star) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Ratings")
	TArray<int32> Distribution;
};

// ========== Favorite Types ==========

/**
 * Result of toggling a world favorite.
 * Matches FavoriteToggleResponse from worlds-service.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWFavoriteResult
{
	GENERATED_BODY()

	/** Whether the world is now favorited */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Favorites")
	bool bIsFavorited = false;

	/** World UUID */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Favorites")
	FString WorldId;
};

// ========== Generic API Result ==========

/**
 * Generic result for all async API operations.
 * Every callback includes this to indicate success/failure.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWApiResult
{
	GENERATED_BODY()

	/** Whether the request succeeded (2xx status) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|API")
	bool bSuccess = false;

	/** Human-readable error message (empty on success) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|API")
	FString ErrorMessage;

	/** HTTP status code (0 if request failed entirely) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|API")
	int32 StatusCode = 0;
};
