// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/UWWorldsTypes.h"
#include "UWWorldsServiceClient.generated.h"

class IHttpRequest;
class IHttpResponse;

/**
 * Multicast delegate broadcast when ANY response returns 401 Unauthorized.
 * Consumers (e.g. FUWEditorAuth, runtime auth subsystem) should subscribe and
 * trigger re-login. After re-login, call SetAuthToken() within 30 seconds to
 * have queued requests replayed automatically.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnAuthExpired);

/**
 * Broadcast when a queued request is dropped because no new auth token arrived
 * within the 30-second replay window.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRequestExpired, const FString&, Endpoint);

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
 * Base URL defaults to http://localhost:8000 (FastAPI default) and can be
 * overridden via:
 *   - The console variable `uw.WorldsServiceBaseUrl` (highest precedence)
 *   - The INI key [/Script/UEWorldsCore.UWWorldsServiceClient] BaseUrl=...
 *   - SetBaseUrl() at runtime.
 */
UCLASS(Config=Game)
class UEWORLDSCORE_API UUWWorldsServiceClient : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// -- Lifecycle --

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// -- Auth lifecycle delegates --

	/** Broadcast when ANY response returns HTTP 401 — consumer should trigger re-login. */
	UPROPERTY(BlueprintAssignable, Category = "UW|WorldsService|Auth")
	FOnAuthExpired OnAuthExpired;

	/** Broadcast when a queued request was dropped (no re-auth within 30s). */
	UPROPERTY(BlueprintAssignable, Category = "UW|WorldsService|Auth")
	FOnRequestExpired OnRequestExpired;

	// -- Configuration --

	/** Set the Bearer token used for all authenticated requests. Replays queued 401-stalled requests. */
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

	/**
	 * Purchase a shop item.
	 *
	 * `PendingPurchaseId` (optional): caller-supplied stable handle for this logical
	 * purchase. While set, the same Idempotency-Key is reused for any retry, so the
	 * backend can de-duplicate. Pass empty to mint a fresh key per call.
	 */
	void PurchaseItem(
		const FString& ItemId,
		const FString& CurrencyId,
		int32 Quantity,
		FOnPurchaseComplete OnComplete,
		const FString& PendingPurchaseId = FString());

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

	/**
	 * Base URL of the worlds-service (no trailing slash).
	 * Config key: [/Script/UEWorldsCore.UWWorldsServiceClient] BaseUrl=...
	 * Default targets the FastAPI dev server, NOT UWEditorHttpServer (which uses 8090).
	 */
	UPROPERTY(Config)
	FString BaseUrl = TEXT("http://localhost:8000");

	/**
	 * Pending idempotency keys, keyed by a caller-provided pending-purchase ID.
	 * Reused across retries of the same logical purchase, then cleared on completion.
	 */
	TMap<FString, FString> PendingIdempotencyKeys;

	/** A request that was deferred because of HTTP 401; replayed when SetAuthToken fires. */
	struct FPendingRequest
	{
		FString Verb;
		FString Endpoint;
		FString Body;
		FString IdempotencyKey;       // empty if not idempotent
		double  QueuedTimeSeconds = 0.0;
		TFunction<void(TSharedPtr<IHttpResponse>, bool)> OnResponse;
	};

	/** FIFO of requests stalled by 401. Drained on next SetAuthToken (within 30s). */
	TArray<FPendingRequest> AuthStalledRequests;

	/** Handle for the 30s sweeper that drops expired stalled requests. */
	FTimerHandle StalledSweepHandle;

	// -- Internal helpers --

	/** Generate a fresh idempotency key (uuid-v4 lower, hyphenated). */
	FString GenerateIdempotencyKey() const;

	/** Look up or create the sticky idempotency key for a given PendingPurchaseId. */
	FString GetOrCreatePendingIdempotencyKey(const FString& PendingPurchaseId);

	/** Drop a sticky idempotency key after the logical purchase completes. */
	void ClearPendingIdempotencyKey(const FString& PendingPurchaseId);

	/** Create a pre-configured HTTP request with auth and content-type headers. */
	TSharedRef<IHttpRequest> CreateRequest(const FString& Verb, const FString& Endpoint) const;

	/** Build a FUWApiResult from an HTTP response. */
	static FUWApiResult MakeApiResult(TSharedPtr<IHttpResponse> Response, bool bConnectedSuccessfully);

	/** Fire an HTTP request and invoke the callback with the raw response. */
	void SendRequest(TSharedRef<IHttpRequest> Request, TFunction<void(TSharedPtr<IHttpResponse>, bool)> OnResponse) const;

	/**
	 * Fire an HTTP request with retry on 5xx / network failure.
	 *
	 * - MaxAttempts: total attempts including the first (default 3).
	 * - Exponential backoff: 200ms, 600ms, 1800ms.
	 * - Does NOT retry on 4xx.
	 * - Does NOT retry POSTs unless `IdempotencyKey` is non-empty.
	 *
	 * For POSTs, pass the Idempotency-Key as both HTTP header and (separately) inject
	 * into the JSON body at the call site (backend `PurchaseRequest.idempotency_key`).
	 */
	void SendRequestWithRetry(
		const FString& Verb,
		const FString& Endpoint,
		const FString& Body,
		const FString& IdempotencyKey,
		int32 MaxAttempts,
		TFunction<void(TSharedPtr<IHttpResponse>, bool)> OnResponse);

	/** Internal: enqueue a request that hit 401, to be replayed after re-auth. */
	void EnqueueStalledRequest(FPendingRequest&& Pending);

	/** Internal: replay any stalled requests after a new auth token arrived. */
	void DrainStalledRequests();

	/** Internal: timer-driven sweep that drops requests stalled > 30 s. */
	void SweepExpiredStalledRequests();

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
