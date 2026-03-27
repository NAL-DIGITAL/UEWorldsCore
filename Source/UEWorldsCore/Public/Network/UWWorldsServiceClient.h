// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/UWWorldsTypes.h"
#include "UWWorldsServiceClient.generated.h"

class IHttpRequest;
class IHttpResponse;

/**
 * HTTP client subsystem for all communication with the worlds-service backend.
 *
 * Provides async methods for:
 *   - World discovery (search, details, trending)
 *   - Economy (balances, shop, purchases, daily rewards)
 *   - Leaderboards (fetch, submit scores)
 *   - Ratings (submit, fetch, aggregate)
 *   - Favorites (toggle, list)
 *
 * All methods are async and fire callbacks on the game thread.
 * Requires an auth token (JWT) to be set before making authenticated calls.
 *
 * Base URL defaults to http://localhost:8090 and can be overridden via the
 * uw.WorldsServiceUrl console variable or SetBaseUrl().
 */
UCLASS()
class UEWORLDSCORE_API UUWWorldsServiceClient : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// -- Lifecycle --

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// -- Configuration --

	/** Set the Bearer token used for all authenticated requests. */
	UFUNCTION(BlueprintCallable, Category = "UW|WorldsService")
	void SetAuthToken(const FString& Token);

	/** Get the current auth token. */
	UFUNCTION(BlueprintPure, Category = "UW|WorldsService")
	const FString& GetAuthToken() const { return AuthToken; }

	/** Override the base URL (e.g. "https://api.nal.digital"). */
	UFUNCTION(BlueprintCallable, Category = "UW|WorldsService")
	void SetBaseUrl(const FString& Url);

	/** Get the current base URL. */
	UFUNCTION(BlueprintPure, Category = "UW|WorldsService")
	const FString& GetBaseUrl() const { return BaseUrl; }

	// ========== Worlds ==========

	DECLARE_DELEGATE_TwoParams(FOnWorldsFetched, const FUWApiResult& /*Result*/, const FUWPaginatedWorlds& /*Worlds*/);

	/** Search/list worlds with filtering and pagination. */
	void FetchWorlds(const FUWWorldQuery& Query, FOnWorldsFetched OnComplete);

	DECLARE_DELEGATE_TwoParams(FOnWorldDetailFetched, const FUWApiResult& /*Result*/, const FUWWorldSummary& /*World*/);

	/** Fetch full details for a single world by UUID. */
	void FetchWorldDetails(const FString& WorldId, FOnWorldDetailFetched OnComplete);

	// ========== Economy ==========

	DECLARE_DELEGATE_TwoParams(FOnBalancesFetched, const FUWApiResult& /*Result*/, const TArray<FUWCurrencyBalanceInfo>& /*Balances*/);

	/** Fetch all currency balances for the authenticated user. */
	void FetchBalances(FOnBalancesFetched OnComplete);

	DECLARE_DELEGATE_TwoParams(FOnShopItemsFetched, const FUWApiResult& /*Result*/, const TArray<FUWShopItemInfo>& /*Items*/);

	/** Fetch the shop catalog, optionally filtered by category. */
	void FetchShopItems(const FString& Category, bool bFeaturedOnly, FOnShopItemsFetched OnComplete);

	DECLARE_DELEGATE_TwoParams(FOnPurchaseComplete, const FUWApiResult& /*Result*/, const FUWPurchaseResult& /*Purchase*/);

	/** Purchase a shop item. */
	void PurchaseItem(const FString& ItemId, const FString& CurrencyId, int32 Quantity, FOnPurchaseComplete OnComplete);

	DECLARE_DELEGATE_TwoParams(FOnDailyRewardStatusFetched, const FUWApiResult& /*Result*/, const FUWDailyRewardStatus& /*Status*/);

	/** Check the daily reward status (streak, already claimed, etc.). */
	void FetchDailyRewardStatus(FOnDailyRewardStatusFetched OnComplete);

	DECLARE_DELEGATE_TwoParams(FOnDailyRewardClaimed, const FUWApiResult& /*Result*/, const FUWDailyRewardInfo& /*Reward*/);

	/** Claim today's daily reward. */
	void ClaimDailyReward(FOnDailyRewardClaimed OnComplete);

	// ========== Leaderboards ==========

	DECLARE_DELEGATE_TwoParams(FOnLeaderboardFetched, const FUWApiResult& /*Result*/, const FUWLeaderboardData& /*Data*/);

	/** Fetch a leaderboard for a world. */
	void FetchLeaderboard(const FString& WorldId, const FString& LeaderboardName, const FString& Period, int32 Limit, FOnLeaderboardFetched OnComplete);

	DECLARE_DELEGATE_TwoParams(FOnLeaderboardNamesFetched, const FUWApiResult& /*Result*/, const TArray<FString>& /*BoardNames*/);

	/** List all leaderboard names defined for a world. */
	void FetchLeaderboardNames(const FString& WorldId, FOnLeaderboardNamesFetched OnComplete);

	// ========== Ratings ==========

	DECLARE_DELEGATE_TwoParams(FOnRatingSubmitted, const FUWApiResult& /*Result*/, const FUWRatingInfo& /*Rating*/);

	/** Submit or update a rating for a world (1-5 score, optional review). */
	void SubmitRating(const FString& WorldId, int32 Score, const FString& Review, FOnRatingSubmitted OnComplete);

	DECLARE_DELEGATE_TwoParams(FOnRatingsFetched, const FUWApiResult& /*Result*/, const FUWPaginatedRatings& /*Ratings*/);

	/** Fetch paginated ratings for a world. */
	void FetchRatings(const FString& WorldId, int32 Page, int32 PerPage, FOnRatingsFetched OnComplete);

	DECLARE_DELEGATE_TwoParams(FOnRatingAggregateFetched, const FUWApiResult& /*Result*/, const FUWRatingAggregate& /*Aggregate*/);

	/** Fetch aggregate rating statistics for a world. */
	void FetchRatingAggregate(const FString& WorldId, FOnRatingAggregateFetched OnComplete);

	// ========== Favorites ==========

	DECLARE_DELEGATE_TwoParams(FOnFavoriteToggled, const FUWApiResult& /*Result*/, const FUWFavoriteResult& /*Favorite*/);

	/** Toggle favorite status on a world. */
	void ToggleFavorite(const FString& WorldId, FOnFavoriteToggled OnComplete);

	DECLARE_DELEGATE_TwoParams(FOnFavoriteWorldsFetched, const FUWApiResult& /*Result*/, const FUWPaginatedWorlds& /*Worlds*/);

	/** Fetch the authenticated user's favorited worlds. */
	void FetchFavorites(int32 Page, int32 PerPage, FOnFavoriteWorldsFetched OnComplete);

private:
	/** Bearer token for Authorization header. */
	UPROPERTY()
	FString AuthToken;

	/** Base URL of the worlds-service (no trailing slash). */
	FString BaseUrl = TEXT("http://localhost:8090");

	// -- Internal helpers --

	/** Create a pre-configured HTTP request with auth and content-type headers. */
	TSharedRef<IHttpRequest> CreateRequest(const FString& Verb, const FString& Endpoint) const;

	/** Build a FUWApiResult from an HTTP response. */
	static FUWApiResult MakeApiResult(TSharedPtr<IHttpResponse> Response, bool bConnectedSuccessfully);

	/** Fire an HTTP request and invoke the callback with the raw response. */
	void SendRequest(TSharedRef<IHttpRequest> Request, TFunction<void(TSharedPtr<IHttpResponse>, bool)> OnResponse) const;

	// -- JSON parsing helpers --

	/** Parse a single FUWWorldSummary from a JSON object (handles snake_case mapping). */
	static FUWWorldSummary ParseWorldInfo(const TSharedPtr<class FJsonObject>& JsonObject);

	/** Parse a FUWLeaderboardEntryInfo from a JSON object. */
	static FUWLeaderboardEntryInfo ParseLeaderboardEntry(const TSharedPtr<class FJsonObject>& JsonObject);

	/** Parse a FUWRatingInfo from a JSON object. */
	static FUWRatingInfo ParseRatingInfo(const TSharedPtr<class FJsonObject>& JsonObject);

	/** Parse a FUWShopItemInfo from a JSON object. */
	static FUWShopItemInfo ParseShopItem(const TSharedPtr<class FJsonObject>& JsonObject);

	/** Parse a FUWCurrencyBalanceInfo from a JSON object. */
	static FUWCurrencyBalanceInfo ParseCurrencyBalance(const TSharedPtr<class FJsonObject>& JsonObject);

	/** Parse a FUWPriceOption from a JSON object. */
	static FUWPriceOption ParsePriceOption(const TSharedPtr<class FJsonObject>& JsonObject);

	/** Parse a PaginatedResponse wrapper and extract the items array JSON. */
	static bool ParsePaginationEnvelope(const TSharedPtr<class FJsonObject>& JsonObject, int32& OutTotal, int32& OutPage, int32& OutPerPage, int32& OutPages, const TArray<TSharedPtr<class FJsonValue>>*& OutItems);
};
