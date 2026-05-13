// Copyright NALWorlds Team. All Rights Reserved.

#include "Network/UWWorldsServiceClient.h"
#include "Network/UWHttpClientUtils.h"
#include "UEWorldsCore.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HttpModule.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Guid.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "TimerManager.h"

// ========================================================================
// Lifecycle
// ========================================================================

void UUWWorldsServiceClient::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Resolution precedence (highest first):
	//   1. Console variable  `uw.WorldsServiceBaseUrl`
	//   2. INI key           [/Script/UEWorldsCore.UWWorldsServiceClient] BaseUrl=...
	//   3. Hard-coded default `http://localhost:8000` (FastAPI dev).
	//
	// API change: CVar renamed `uw.WorldsServiceUrl` -> `uw.WorldsServiceBaseUrl` for clarity
	// and to disambiguate from the editor HTTP server (port 8090).

	// 2. INI (applied first so CVar can override)
	{
		FString IniValue;
		if (GConfig && GConfig->GetString(
			TEXT("/Script/UEWorldsCore.UWWorldsServiceClient"),
			TEXT("BaseUrl"),
			IniValue,
			GGameIni)
			&& !IniValue.IsEmpty())
		{
			BaseUrl = IniValue;
		}
	}

	// 1. CVar override (wins over INI)
	static const auto* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("uw.WorldsServiceBaseUrl"));
	if (CVar)
	{
		const FString CvarValue = CVar->GetString();
		if (!CvarValue.IsEmpty())
		{
			BaseUrl = CvarValue;
		}
	}

	// Strip trailing slash for consistency
	if (BaseUrl.EndsWith(TEXT("/")))
	{
		BaseUrl.LeftChopInline(1);
	}

	UE_LOG(LogUEWorldsCore, Log, TEXT("UWWorldsServiceClient initialized — BaseUrl: %s"), *BaseUrl);
}

void UUWWorldsServiceClient::Deinitialize()
{
	Super::Deinitialize();
}

// ========================================================================
// Configuration
// ========================================================================

void UUWWorldsServiceClient::SetAuthToken(const FString& Token)
{
	AuthToken = Token;

	// Replay any requests stalled on 401 — they will pick up the new token via
	// CreateRequest() reading the (now updated) AuthToken member.
	if (!Token.IsEmpty() && AuthStalledRequests.Num() > 0)
	{
		DrainStalledRequests();
	}
}

void UUWWorldsServiceClient::SetBaseUrl(const FString& Url)
{
	BaseUrl = Url;
	// Strip trailing slash for consistency
	if (BaseUrl.EndsWith(TEXT("/")))
	{
		BaseUrl.LeftChopInline(1);
	}
}

// ========================================================================
// Internal Helpers
// ========================================================================

TSharedRef<IHttpRequest> UUWWorldsServiceClient::CreateRequest(const FString& Verb, const FString& Endpoint) const
{
	TSharedRef<IHttpRequest> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(BaseUrl + Endpoint);
	Request->SetVerb(Verb);
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetHeader(TEXT("Accept"), TEXT("application/json"));

	if (!AuthToken.IsEmpty())
	{
		Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *AuthToken));
	}
	else
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("UWWorldsServiceClient: No auth token set — sending unauthenticated request to %s"), *Endpoint);
	}

	return Request;
}

FUWApiResult UUWWorldsServiceClient::MakeApiResult(TSharedPtr<IHttpResponse> Response, bool bConnectedSuccessfully)
{
	FUWApiResult Result;

	if (!bConnectedSuccessfully || !Response.IsValid())
	{
		Result.bSuccess = false;
		Result.ErrorMessage = TEXT("Connection failed — could not reach worlds-service");
		Result.StatusCode = 0;
		return Result;
	}

	Result.StatusCode = Response->GetResponseCode();
	Result.bSuccess = (Result.StatusCode >= 200 && Result.StatusCode < 300);

	if (!Result.bSuccess)
	{
		// Try to extract error detail from JSON response body
		TSharedPtr<FJsonObject> ErrorJson;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
		if (FJsonSerializer::Deserialize(Reader, ErrorJson) && ErrorJson.IsValid())
		{
			Result.ErrorMessage = ErrorJson->GetStringField(TEXT("detail"));
			if (Result.ErrorMessage.IsEmpty())
			{
				Result.ErrorMessage = ErrorJson->GetStringField(TEXT("message"));
			}
		}
		if (Result.ErrorMessage.IsEmpty())
		{
			Result.ErrorMessage = FString::Printf(TEXT("HTTP %d"), Result.StatusCode);
		}
	}

	return Result;
}

void UUWWorldsServiceClient::SendRequest(TSharedRef<IHttpRequest> Request, TFunction<void(TSharedPtr<IHttpResponse>, bool)> OnResponse) const
{
	Request->OnProcessRequestComplete().BindLambda(
		[OnResponse = MoveTemp(OnResponse)](FHttpRequestPtr /*Req*/, FHttpResponsePtr Resp, bool bSuccess)
		{
			if (OnResponse)
			{
				OnResponse(Resp, bSuccess);
			}
		});

	Request->ProcessRequest();
}

// ----------------------------------------------------------------------------
// Idempotency
// ----------------------------------------------------------------------------

FString UUWWorldsServiceClient::GenerateIdempotencyKey() const
{
	return UW::Http::GenerateIdempotencyKey();
}

FString UUWWorldsServiceClient::GetOrCreatePendingIdempotencyKey(const FString& PendingPurchaseId)
{
	if (PendingPurchaseId.IsEmpty())
	{
		return GenerateIdempotencyKey();
	}
	if (FString* Existing = PendingIdempotencyKeys.Find(PendingPurchaseId))
	{
		return *Existing;
	}
	const FString NewKey = GenerateIdempotencyKey();
	PendingIdempotencyKeys.Add(PendingPurchaseId, NewKey);
	return NewKey;
}

void UUWWorldsServiceClient::ClearPendingIdempotencyKey(const FString& PendingPurchaseId)
{
	if (!PendingPurchaseId.IsEmpty())
	{
		PendingIdempotencyKeys.Remove(PendingPurchaseId);
	}
}

// ----------------------------------------------------------------------------
// Retry / 401 Queue / Sweeper
// ----------------------------------------------------------------------------

void UUWWorldsServiceClient::SendRequestWithRetry(
	const FString& Verb,
	const FString& Endpoint,
	const FString& Body,
	const FString& IdempotencyKey,
	int32 MaxAttempts,
	TFunction<void(TSharedPtr<IHttpResponse>, bool)> OnResponse)
{
	MaxAttempts = FMath::Max(1, MaxAttempts);

	const bool bIsPost = (Verb.Equals(TEXT("POST"), ESearchCase::IgnoreCase));
	const bool bRetryable = !bIsPost || !IdempotencyKey.IsEmpty();

	// Shared mutable state for the retry chain, held on the heap so the lambda
	// can recurse safely after returning from the outer scope.
	struct FAttemptState
	{
		int32 Attempt = 0;
		TFunction<void()> Fire;
	};
	TSharedRef<FAttemptState> State = MakeShared<FAttemptState>();

	TWeakObjectPtr<UUWWorldsServiceClient> WeakThis(this);

	State->Fire = [WeakThis, Verb, Endpoint, Body, IdempotencyKey, MaxAttempts, bRetryable, State,
				   OnResponseShared = MakeShared<TFunction<void(TSharedPtr<IHttpResponse>, bool)>>(MoveTemp(OnResponse))]()
	{
		UUWWorldsServiceClient* Self = WeakThis.Get();
		if (!Self)
		{
			return;
		}

		TSharedRef<IHttpRequest> Request = Self->CreateRequest(Verb, Endpoint);
		if (!IdempotencyKey.IsEmpty())
		{
			Request->SetHeader(TEXT("Idempotency-Key"), IdempotencyKey);
		}
		if (!Body.IsEmpty())
		{
			Request->SetContentAsString(Body);
		}

		Request->OnProcessRequestComplete().BindLambda(
			[WeakThis, State, MaxAttempts, bRetryable, OnResponseShared]
			(FHttpRequestPtr /*Req*/, FHttpResponsePtr Resp, bool bSuccess)
			{
				const int32 StatusCode = (bSuccess && Resp.IsValid()) ? Resp->GetResponseCode() : 0;

				if (StatusCode == 401)
				{
					if (UUWWorldsServiceClient* Self2 = WeakThis.Get())
					{
						Self2->OnAuthExpired.Broadcast();
					}
				}

				const bool bNetworkFailure = !bSuccess || !Resp.IsValid();
				const bool bServerError = !bNetworkFailure && UW::Http::IsRetryableServerError(StatusCode);
				const bool bClientError = !bNetworkFailure && UW::Http::IsClientError(StatusCode);

				const bool bShouldRetry =
					bRetryable
					&& State->Attempt + 1 < MaxAttempts
					&& !bClientError
					&& (bNetworkFailure || bServerError);

				if (!bShouldRetry)
				{
					if (*OnResponseShared)
					{
						(*OnResponseShared)(Resp, bSuccess);
					}
					return;
				}

				const int32 BackoffMs = UW::Http::GetBackoffMs(State->Attempt);
				++State->Attempt;

				UE_LOG(LogUEWorldsCore, Log,
					TEXT("UWWorldsServiceClient: retrying (attempt %d/%d) after %d ms — status=%d"),
					State->Attempt + 1, MaxAttempts, BackoffMs, StatusCode);

				UUWWorldsServiceClient* Self2 = WeakThis.Get();
				if (Self2)
				{
					if (UGameInstance* GI = Self2->GetGameInstance())
					{
						if (UWorld* World = GI->GetWorld())
						{
							FTimerHandle Tmp;
							World->GetTimerManager().SetTimer(
								Tmp,
								FTimerDelegate::CreateLambda([State]()
								{
									if (State->Fire)
									{
										State->Fire();
									}
								}),
								static_cast<float>(BackoffMs) / 1000.0f,
								/*bLoop=*/false);
							return;
						}
					}
				}

				// Fallback: no world/timer manager — fire immediately
				if (State->Fire)
				{
					State->Fire();
				}
			});

		Request->ProcessRequest();
	};

	State->Fire();
}

void UUWWorldsServiceClient::EnqueueStalledRequest(FPendingRequest&& Pending)
{
	Pending.QueuedTimeSeconds = FPlatformTime::Seconds();
	AuthStalledRequests.Add(MoveTemp(Pending));

	// Start the 30s sweeper if not already running
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UWorld* World = GI->GetWorld())
		{
			if (!World->GetTimerManager().IsTimerActive(StalledSweepHandle))
			{
				World->GetTimerManager().SetTimer(
					StalledSweepHandle,
					FTimerDelegate::CreateUObject(this, &UUWWorldsServiceClient::SweepExpiredStalledRequests),
					/*Rate=*/5.0f,
					/*bLoop=*/true);
			}
		}
	}
}

void UUWWorldsServiceClient::DrainStalledRequests()
{
	TArray<FPendingRequest> ToReplay = MoveTemp(AuthStalledRequests);
	AuthStalledRequests.Reset();

	for (FPendingRequest& Pending : ToReplay)
	{
		SendRequestWithRetry(
			Pending.Verb,
			Pending.Endpoint,
			Pending.Body,
			Pending.IdempotencyKey,
			/*MaxAttempts=*/3,
			MoveTemp(Pending.OnResponse));
	}
}

void UUWWorldsServiceClient::SweepExpiredStalledRequests()
{
	const double Now = FPlatformTime::Seconds();
	for (int32 i = AuthStalledRequests.Num() - 1; i >= 0; --i)
	{
		if (Now - AuthStalledRequests[i].QueuedTimeSeconds > 30.0)
		{
			OnRequestExpired.Broadcast(AuthStalledRequests[i].Endpoint);
			AuthStalledRequests.RemoveAt(i);
		}
	}

	if (AuthStalledRequests.Num() == 0)
	{
		if (UGameInstance* GI = GetGameInstance())
		{
			if (UWorld* World = GI->GetWorld())
			{
				World->GetTimerManager().ClearTimer(StalledSweepHandle);
			}
		}
	}
}

// ========================================================================
// JSON Parsing Helpers
// ========================================================================

bool UUWWorldsServiceClient::ParsePaginationEnvelope(
	const TSharedPtr<FJsonObject>& JsonObject,
	int32& OutTotal, int32& OutPage, int32& OutPerPage, int32& OutPages,
	const TArray<TSharedPtr<FJsonValue>>*& OutItems)
{
	if (!JsonObject.IsValid())
	{
		return false;
	}

	OutTotal = static_cast<int32>(JsonObject->GetNumberField(TEXT("total")));
	OutPage = static_cast<int32>(JsonObject->GetNumberField(TEXT("page")));
	OutPerPage = static_cast<int32>(JsonObject->GetNumberField(TEXT("per_page")));
	OutPages = static_cast<int32>(JsonObject->GetNumberField(TEXT("pages")));

	return JsonObject->TryGetArrayField(TEXT("items"), OutItems);
}

FUWWorldSummary UUWWorldsServiceClient::ParseWorldInfo(const TSharedPtr<FJsonObject>& Obj)
{
	FUWWorldSummary Info;
	if (!Obj.IsValid())
	{
		return Info;
	}

	Info.WorldId = Obj->GetStringField(TEXT("id"));
	Info.Slug = Obj->GetStringField(TEXT("slug"));
	Info.Name = Obj->GetStringField(TEXT("name"));
	Obj->TryGetStringField(TEXT("description"), Info.Description);
	Obj->TryGetStringField(TEXT("short_description"), Info.ShortDescription);
	Obj->TryGetStringField(TEXT("thumbnail_url"), Info.ThumbnailUrl);

	double CreatorIdDouble = 0;
	if (Obj->TryGetNumberField(TEXT("creator_id"), CreatorIdDouble))
	{
		Info.CreatorId = static_cast<int32>(CreatorIdDouble);
	}

	double AvgRating = 0;
	if (Obj->TryGetNumberField(TEXT("average_rating"), AvgRating))
	{
		Info.AverageRating = static_cast<float>(AvgRating);
	}

	double RatingCnt = 0;
	if (Obj->TryGetNumberField(TEXT("rating_count"), RatingCnt))
	{
		Info.RatingCount = static_cast<int32>(RatingCnt);
	}

	// genre_tags array
	const TArray<TSharedPtr<FJsonValue>>* TagsArray = nullptr;
	if (Obj->TryGetArrayField(TEXT("genre_tags"), TagsArray))
	{
		for (const auto& TagVal : *TagsArray)
		{
			FString Tag;
			if (TagVal->TryGetString(Tag))
			{
				Info.GenreTags.Add(Tag);
			}
		}
	}

	double TotalPlaysVal = 0;
	if (Obj->TryGetNumberField(TEXT("total_plays"), TotalPlaysVal))
	{
		Info.TotalPlays = static_cast<int32>(TotalPlaysVal);
	}

	double TotalDlVal = 0;
	if (Obj->TryGetNumberField(TEXT("total_downloads"), TotalDlVal))
	{
		Info.TotalDownloads = static_cast<int32>(TotalDlVal);
	}

	Obj->TryGetStringField(TEXT("visibility"), Info.Visibility);
	Obj->TryGetStringField(TEXT("status"), Info.Status);
	Obj->TryGetStringField(TEXT("content_rating"), Info.ContentRating);
	Obj->TryGetStringField(TEXT("created_at"), Info.CreatedAt);

	// Detail-only fields (may be absent in summary responses)
	const TArray<TSharedPtr<FJsonValue>>* ModulesArray = nullptr;
	if (Obj->TryGetArrayField(TEXT("required_modules"), ModulesArray))
	{
		for (const auto& ModVal : *ModulesArray)
		{
			FString Mod;
			if (ModVal->TryGetString(Mod))
			{
				Info.RequiredModules.Add(Mod);
			}
		}
	}

	Obj->TryGetStringField(TEXT("verification_tier"), Info.VerificationTier);
	Obj->TryGetBoolField(TEXT("has_native_code"), Info.bHasNativeCode);

	double PlayerCapVal = 0;
	if (Obj->TryGetNumberField(TEXT("player_capacity"), PlayerCapVal))
	{
		Info.PlayerCapacity = static_cast<int32>(PlayerCapVal);
	}

	double FeatRank = 0;
	if (Obj->TryGetNumberField(TEXT("featured_rank"), FeatRank))
	{
		Info.FeaturedRank = static_cast<int32>(FeatRank);
	}

	const TArray<TSharedPtr<FJsonValue>>* WarningsArray = nullptr;
	if (Obj->TryGetArrayField(TEXT("content_warnings"), WarningsArray))
	{
		for (const auto& WarnVal : *WarningsArray)
		{
			FString Warn;
			if (WarnVal->TryGetString(Warn))
			{
				Info.ContentWarnings.Add(Warn);
			}
		}
	}

	double P7d = 0;
	if (Obj->TryGetNumberField(TEXT("plays_last_7d"), P7d))
	{
		Info.PlaysLast7d = static_cast<int32>(P7d);
	}

	double P30d = 0;
	if (Obj->TryGetNumberField(TEXT("plays_last_30d"), P30d))
	{
		Info.PlaysLast30d = static_cast<int32>(P30d);
	}

	return Info;
}

FUWLeaderboardEntryInfo UUWWorldsServiceClient::ParseLeaderboardEntry(const TSharedPtr<FJsonObject>& Obj)
{
	FUWLeaderboardEntryInfo Entry;
	if (!Obj.IsValid())
	{
		return Entry;
	}

	double RankVal = 0;
	if (Obj->TryGetNumberField(TEXT("rank"), RankVal))
	{
		Entry.Rank = static_cast<int32>(RankVal);
	}

	Entry.PlayerId = Obj->GetStringField(TEXT("player_id"));
	Entry.PlayerName = Obj->GetStringField(TEXT("player_name"));

	double ScoreVal = 0;
	if (Obj->TryGetNumberField(TEXT("score"), ScoreVal))
	{
		Entry.Score = static_cast<float>(ScoreVal);
	}

	Obj->TryGetStringField(TEXT("created_at"), Entry.CreatedAt);

	return Entry;
}

FUWRatingInfo UUWWorldsServiceClient::ParseRatingInfo(const TSharedPtr<FJsonObject>& Obj)
{
	FUWRatingInfo Info;
	if (!Obj.IsValid())
	{
		return Info;
	}

	Info.RatingId = Obj->GetStringField(TEXT("id"));
	Info.WorldId = Obj->GetStringField(TEXT("world_id"));

	double UserIdVal = 0;
	if (Obj->TryGetNumberField(TEXT("user_id"), UserIdVal))
	{
		Info.UserId = static_cast<int32>(UserIdVal);
	}

	double ScoreVal = 0;
	if (Obj->TryGetNumberField(TEXT("score"), ScoreVal))
	{
		Info.Score = static_cast<int32>(ScoreVal);
	}

	Obj->TryGetStringField(TEXT("review"), Info.Review);
	Obj->TryGetStringField(TEXT("created_at"), Info.CreatedAt);
	Obj->TryGetStringField(TEXT("updated_at"), Info.UpdatedAt);

	return Info;
}

FUWPriceOption UUWWorldsServiceClient::ParsePriceOption(const TSharedPtr<FJsonObject>& Obj)
{
	FUWPriceOption Price;
	if (!Obj.IsValid())
	{
		return Price;
	}

	Obj->TryGetStringField(TEXT("currency_id"), Price.CurrencyId);

	// Currency amounts are integer-only per backend schema; defensive round-half-to-even.
	double AmtVal = 0;
	if (Obj->TryGetNumberField(TEXT("amount"), AmtVal))
	{
		Price.Amount = static_cast<int32>(FMath::RoundHalfToEven(AmtVal));
	}

	double OrigVal = 0;
	if (Obj->TryGetNumberField(TEXT("original_amount"), OrigVal))
	{
		Price.OriginalAmount = static_cast<int32>(FMath::RoundHalfToEven(OrigVal));
	}

	return Price;
}

FUWShopItemInfo UUWWorldsServiceClient::ParseShopItem(const TSharedPtr<FJsonObject>& Obj)
{
	FUWShopItemInfo Item;
	if (!Obj.IsValid())
	{
		return Item;
	}

	Item.ItemId = Obj->GetStringField(TEXT("item_id"));
	Item.DisplayName = Obj->GetStringField(TEXT("display_name"));
	Obj->TryGetStringField(TEXT("description"), Item.Description);
	Obj->TryGetStringField(TEXT("category"), Item.Category);
	Obj->TryGetStringField(TEXT("granted_item_id"), Item.GrantedItemId);
	Obj->TryGetStringField(TEXT("granted_item_type"), Item.GrantedItemType);
	Obj->TryGetBoolField(TEXT("is_limited"), Item.bIsLimited);

	double StockVal = 0;
	if (Obj->TryGetNumberField(TEXT("stock_remaining"), StockVal))
	{
		Item.StockRemaining = static_cast<int32>(StockVal);
	}

	double LevelVal = 0;
	if (Obj->TryGetNumberField(TEXT("required_level"), LevelVal))
	{
		Item.RequiredLevel = static_cast<int32>(LevelVal);
	}

	Obj->TryGetBoolField(TEXT("is_featured"), Item.bIsFeatured);
	Obj->TryGetBoolField(TEXT("is_active"), Item.bIsActive);

	// Parse prices array
	const TArray<TSharedPtr<FJsonValue>>* PricesArray = nullptr;
	if (Obj->TryGetArrayField(TEXT("prices"), PricesArray))
	{
		for (const auto& PriceVal : *PricesArray)
		{
			const TSharedPtr<FJsonObject>* PriceObj = nullptr;
			if (PriceVal->TryGetObject(PriceObj))
			{
				Item.Prices.Add(ParsePriceOption(*PriceObj));
			}
		}
	}

	// Parse tags array
	const TArray<TSharedPtr<FJsonValue>>* TagsArray = nullptr;
	if (Obj->TryGetArrayField(TEXT("tags"), TagsArray))
	{
		for (const auto& TagVal : *TagsArray)
		{
			FString Tag;
			if (TagVal->TryGetString(Tag))
			{
				Item.Tags.Add(Tag);
			}
		}
	}

	return Item;
}

FUWCurrencyBalanceInfo UUWWorldsServiceClient::ParseCurrencyBalance(const TSharedPtr<FJsonObject>& Obj)
{
	FUWCurrencyBalanceInfo Balance;
	if (!Obj.IsValid())
	{
		return Balance;
	}

	Obj->TryGetStringField(TEXT("currency_id"), Balance.CurrencyId);

	// Currency amounts MUST be integers per backend schema. We defensively round
	// half-to-even on the off chance the JSON value has a fractional part (e.g. a
	// proxy injected a decimal) — and warn so the bug is surfaced.
	auto ParseCurrencyInt = [](const TSharedPtr<FJsonObject>& O, const TCHAR* Field, int32& Out)
	{
		double V = 0.0;
		if (!O->TryGetNumberField(Field, V))
		{
			return;
		}
		const double Fractional = FMath::Abs(V - FMath::TruncToDouble(V));
		if (Fractional > KINDA_SMALL_NUMBER)
		{
			UE_LOG(LogUEWorldsCore, Warning,
				TEXT("ParseCurrencyBalance: field '%s' had fractional part (%f) — rounding half-to-even."),
				Field, V);
		}
		Out = static_cast<int32>(FMath::RoundHalfToEven(V));
	};

	ParseCurrencyInt(Obj, TEXT("amount"),          Balance.Amount);
	ParseCurrencyInt(Obj, TEXT("lifetime_earned"), Balance.LifetimeEarned);
	ParseCurrencyInt(Obj, TEXT("lifetime_spent"),  Balance.LifetimeSpent);

	return Balance;
}

// ========================================================================
// Helper: Parse JSON response body
// ========================================================================

namespace
{
	/** Deserialize HTTP response content into a JSON object. Returns nullptr on failure. */
	TSharedPtr<FJsonObject> ParseJsonResponse(TSharedPtr<IHttpResponse> Response)
	{
		if (!Response.IsValid())
		{
			return nullptr;
		}

		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
		if (!FJsonSerializer::Deserialize(Reader, JsonObject))
		{
			return nullptr;
		}

		return JsonObject;
	}
}

// ========================================================================
// Worlds
// ========================================================================

void UUWWorldsServiceClient::FetchWorlds(const FUWWorldQuery& Query, FOnWorldsFetched OnComplete)
{
	// Build query string from FUWWorldQuery
	FString Endpoint = TEXT("/api/v1/worlds/?");

	TArray<FString> Params;

	if (!Query.SearchText.IsEmpty())
	{
		Params.Add(FString::Printf(TEXT("search=%s"), *FGenericPlatformHttp::UrlEncode(Query.SearchText)));
	}
	if (!Query.Genre.IsEmpty())
	{
		Params.Add(FString::Printf(TEXT("genre=%s"), *FGenericPlatformHttp::UrlEncode(Query.Genre)));
	}
	if (!Query.SortBy.IsEmpty())
	{
		Params.Add(FString::Printf(TEXT("sort_by=%s"), *FGenericPlatformHttp::UrlEncode(Query.SortBy)));
	}
	Params.Add(FString::Printf(TEXT("descending=%s"), Query.bDescending ? TEXT("true") : TEXT("false")));
	Params.Add(FString::Printf(TEXT("page=%d"), Query.Page));
	Params.Add(FString::Printf(TEXT("per_page=%d"), FMath::Clamp(Query.PerPage, 1, 100)));
	if (!Query.ContentRating.IsEmpty())
	{
		Params.Add(FString::Printf(TEXT("content_rating=%s"), *FGenericPlatformHttp::UrlEncode(Query.ContentRating)));
	}
	if (!Query.Visibility.IsEmpty())
	{
		Params.Add(FString::Printf(TEXT("visibility=%s"), *FGenericPlatformHttp::UrlEncode(Query.Visibility)));
	}
	if (Query.bFeaturedOnly)
	{
		Params.Add(TEXT("featured=true"));
	}
	for (const FString& Tag : Query.Tags)
	{
		Params.Add(FString::Printf(TEXT("tags=%s"), *FGenericPlatformHttp::UrlEncode(Tag)));
	}

	Endpoint += FString::Join(Params, TEXT("&"));

	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), Endpoint);

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWPaginatedWorlds PaginatedWorlds;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				int32 Total = 0, Page = 0, PerPage = 0, Pages = 0;
				const TArray<TSharedPtr<FJsonValue>>* ItemsArray = nullptr;

				if (ParsePaginationEnvelope(Json, Total, Page, PerPage, Pages, ItemsArray) && ItemsArray)
				{
					PaginatedWorlds.Total = Total;
					PaginatedWorlds.Page = Page;
					PaginatedWorlds.PerPage = PerPage;
					PaginatedWorlds.Pages = Pages;

					for (const auto& ItemVal : *ItemsArray)
					{
						const TSharedPtr<FJsonObject>* ItemObj = nullptr;
						if (ItemVal->TryGetObject(ItemObj))
						{
							PaginatedWorlds.Items.Add(ParseWorldInfo(*ItemObj));
						}
					}
				}
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, PaginatedWorlds);
	});
}

void UUWWorldsServiceClient::FetchWorldDetails(const FString& WorldId, FOnWorldDetailFetched OnComplete)
{
	const FString Endpoint = FString::Printf(TEXT("/api/v1/worlds/%s"), *WorldId);
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), Endpoint);

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWWorldSummary WorldInfo;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				WorldInfo = ParseWorldInfo(Json);
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, WorldInfo);
	});
}

// ========================================================================
// Economy
// ========================================================================

void UUWWorldsServiceClient::FetchBalances(FOnBalancesFetched OnComplete)
{
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), TEXT("/api/v1/economy/balances"));

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		TArray<FUWCurrencyBalanceInfo> Balances;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				const TArray<TSharedPtr<FJsonValue>>* BalancesArray = nullptr;
				if (Json->TryGetArrayField(TEXT("balances"), BalancesArray))
				{
					for (const auto& BalVal : *BalancesArray)
					{
						const TSharedPtr<FJsonObject>* BalObj = nullptr;
						if (BalVal->TryGetObject(BalObj))
						{
							Balances.Add(ParseCurrencyBalance(*BalObj));
						}
					}
				}
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, Balances);
	});
}

void UUWWorldsServiceClient::FetchShopItems(const FString& Category, bool bFeaturedOnly, FOnShopItemsFetched OnComplete)
{
	FString Endpoint = TEXT("/api/v1/economy/shop?");
	TArray<FString> Params;

	if (!Category.IsEmpty())
	{
		Params.Add(FString::Printf(TEXT("category=%s"), *FGenericPlatformHttp::UrlEncode(Category)));
	}
	if (bFeaturedOnly)
	{
		Params.Add(TEXT("featured=true"));
	}

	Endpoint += FString::Join(Params, TEXT("&"));

	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), Endpoint);

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		TArray<FUWShopItemInfo> Items;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				// ShopCatalogResponse has "items" and "bundles" arrays
				const TArray<TSharedPtr<FJsonValue>>* ItemsArray = nullptr;
				if (Json->TryGetArrayField(TEXT("items"), ItemsArray))
				{
					for (const auto& ItemVal : *ItemsArray)
					{
						const TSharedPtr<FJsonObject>* ItemObj = nullptr;
						if (ItemVal->TryGetObject(ItemObj))
						{
							Items.Add(ParseShopItem(*ItemObj));
						}
					}
				}
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, Items);
	});
}

// API change: added optional PendingPurchaseId for sticky idempotency-key reuse across retries.
void UUWWorldsServiceClient::PurchaseItem(
	const FString& ItemId,
	const FString& CurrencyId,
	int32 Quantity,
	FOnPurchaseComplete OnComplete,
	const FString& PendingPurchaseId)
{
	// One key reused for header AND body (and across retries if PendingPurchaseId is set).
	const FString IdemKey = GetOrCreatePendingIdempotencyKey(PendingPurchaseId);

	TSharedPtr<FJsonObject> Body = MakeShareable(new FJsonObject);
	Body->SetStringField(TEXT("item_id"), ItemId);
	Body->SetStringField(TEXT("currency_id"), CurrencyId);
	Body->SetNumberField(TEXT("quantity"), Quantity);
	Body->SetStringField(TEXT("idempotency_key"), IdemKey);

	FString JsonBody;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonBody);
	FJsonSerializer::Serialize(Body.ToSharedRef(), Writer);

	SendRequestWithRetry(
		TEXT("POST"),
		TEXT("/api/v1/economy/shop/purchase"),
		JsonBody,
		IdemKey,
		/*MaxAttempts=*/3,
		[this, OnComplete, PendingPurchaseId](TSharedPtr<IHttpResponse> Response, bool bSuccess)
		{
			FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
			FUWPurchaseResult PurchaseResult;

			if (ApiResult.bSuccess)
			{
				TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
				if (Json.IsValid())
				{
					Json->TryGetBoolField(TEXT("success"), PurchaseResult.bSuccess);
					Json->TryGetStringField(TEXT("transaction_id"), PurchaseResult.TransactionId);
					Json->TryGetStringField(TEXT("item_id"), PurchaseResult.ItemId);

					double QtyVal = 0;
					if (Json->TryGetNumberField(TEXT("quantity"), QtyVal))
					{
						// Defensive: round half-to-even on the off chance backend sends a float.
						PurchaseResult.Quantity = static_cast<int32>(FMath::RoundHalfToEven(QtyVal));
					}

					double CostVal = 0;
					if (Json->TryGetNumberField(TEXT("cost"), CostVal))
					{
						PurchaseResult.Cost = static_cast<int32>(FMath::RoundHalfToEven(CostVal));
					}

					Json->TryGetStringField(TEXT("currency_id"), PurchaseResult.CurrencyId);

					double BalVal = 0;
					if (Json->TryGetNumberField(TEXT("new_balance"), BalVal))
					{
						PurchaseResult.NewBalance = static_cast<int32>(FMath::RoundHalfToEven(BalVal));
					}
				}
				else
				{
					ApiResult.bSuccess = false;
					ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
				}
			}

			// Logical purchase completed (success OR final 4xx failure) — drop the sticky key.
			ClearPendingIdempotencyKey(PendingPurchaseId);

			OnComplete.ExecuteIfBound(ApiResult, PurchaseResult);
		});
}

void UUWWorldsServiceClient::FetchDailyRewardStatus(FOnDailyRewardStatusFetched OnComplete)
{
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), TEXT("/api/v1/economy/daily-reward"));

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWDailyRewardStatus Status;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				Json->TryGetBoolField(TEXT("claimed_today"), Status.bClaimedToday);

				double StreakVal = 0;
				if (Json->TryGetNumberField(TEXT("current_streak"), StreakVal))
				{
					Status.CurrentStreak = static_cast<int32>(StreakVal);
				}

				double NextDayVal = 0;
				if (Json->TryGetNumberField(TEXT("next_reward_day"), NextDayVal))
				{
					Status.NextRewardDay = static_cast<int32>(NextDayVal);
				}

				Json->TryGetStringField(TEXT("last_claim_date"), Status.LastClaimDate);
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, Status);
	});
}

void UUWWorldsServiceClient::ClaimDailyReward(FOnDailyRewardClaimed OnComplete)
{
	// POST with empty body
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("POST"), TEXT("/api/v1/economy/daily-reward/claim"));
	Request->SetContentAsString(TEXT("{}"));

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWDailyRewardInfo Reward;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				double DayVal = 0;
				if (Json->TryGetNumberField(TEXT("day_number"), DayVal))
				{
					Reward.DayNumber = static_cast<int32>(DayVal);
				}

				double StreakVal = 0;
				if (Json->TryGetNumberField(TEXT("streak"), StreakVal))
				{
					Reward.Streak = static_cast<int32>(StreakVal);
				}

				// rewards is an array of dicts, each with currency_id and amount
				const TArray<TSharedPtr<FJsonValue>>* RewardsArray = nullptr;
				if (Json->TryGetArrayField(TEXT("rewards"), RewardsArray))
				{
					for (const auto& RewardVal : *RewardsArray)
					{
						const TSharedPtr<FJsonObject>* RewardObj = nullptr;
						if (RewardVal->TryGetObject(RewardObj))
						{
							Reward.Rewards.Add(ParsePriceOption(*RewardObj));
						}
					}
				}
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, Reward);
	});
}

// ========================================================================
// Leaderboards
// ========================================================================

void UUWWorldsServiceClient::FetchLeaderboard(
	const FString& WorldId,
	const FString& LeaderboardName,
	const FString& Period,
	int32 Limit,
	FOnLeaderboardFetched OnComplete)
{
	const FString Endpoint = FString::Printf(
		TEXT("/api/v1/leaderboards/worlds/%s/%s?period=%s&limit=%d"),
		*WorldId,
		*FGenericPlatformHttp::UrlEncode(LeaderboardName),
		*FGenericPlatformHttp::UrlEncode(Period.IsEmpty() ? TEXT("all_time") : Period),
		FMath::Clamp(Limit, 1, 500));

	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), Endpoint);

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWLeaderboardData Data;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				Data.WorldId = Json->GetStringField(TEXT("world_id"));
				Data.LeaderboardName = Json->GetStringField(TEXT("leaderboard_name"));
				Data.Period = Json->GetStringField(TEXT("period"));

				double TotalVal = 0;
				if (Json->TryGetNumberField(TEXT("total_entries"), TotalVal))
				{
					Data.TotalEntries = static_cast<int32>(TotalVal);
				}

				double PlayerRankVal = 0;
				if (Json->TryGetNumberField(TEXT("player_rank"), PlayerRankVal))
				{
					Data.PlayerRank = static_cast<int32>(PlayerRankVal);
				}

				const TArray<TSharedPtr<FJsonValue>>* EntriesArray = nullptr;
				if (Json->TryGetArrayField(TEXT("entries"), EntriesArray))
				{
					for (const auto& EntryVal : *EntriesArray)
					{
						const TSharedPtr<FJsonObject>* EntryObj = nullptr;
						if (EntryVal->TryGetObject(EntryObj))
						{
							Data.Entries.Add(ParseLeaderboardEntry(*EntryObj));
						}
					}
				}
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, Data);
	});
}

void UUWWorldsServiceClient::FetchLeaderboardNames(const FString& WorldId, FOnLeaderboardNamesFetched OnComplete)
{
	const FString Endpoint = FString::Printf(TEXT("/api/v1/leaderboards/worlds/%s/boards"), *WorldId);
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), Endpoint);

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		TArray<FString> BoardNames;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				const TArray<TSharedPtr<FJsonValue>>* BoardsArray = nullptr;
				if (Json->TryGetArrayField(TEXT("boards"), BoardsArray))
				{
					for (const auto& BoardVal : *BoardsArray)
					{
						FString Name;
						if (BoardVal->TryGetString(Name))
						{
							BoardNames.Add(Name);
						}
					}
				}
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, BoardNames);
	});
}

// ========================================================================
// Ratings
// ========================================================================

void UUWWorldsServiceClient::SubmitRating(const FString& WorldId, int32 Score, const FString& Review, FOnRatingSubmitted OnComplete)
{
	TSharedPtr<FJsonObject> Body = MakeShareable(new FJsonObject);
	Body->SetNumberField(TEXT("score"), FMath::Clamp(Score, 1, 5));
	if (!Review.IsEmpty())
	{
		Body->SetStringField(TEXT("review"), Review);
	}

	FString JsonBody;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&JsonBody);
	FJsonSerializer::Serialize(Body.ToSharedRef(), Writer);

	const FString Endpoint = FString::Printf(TEXT("/api/v1/worlds/%s/ratings"), *WorldId);
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("POST"), Endpoint);
	Request->SetContentAsString(JsonBody);

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWRatingInfo RatingInfo;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				RatingInfo = ParseRatingInfo(Json);
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, RatingInfo);
	});
}

void UUWWorldsServiceClient::FetchRatings(const FString& WorldId, int32 Page, int32 PerPage, FOnRatingsFetched OnComplete)
{
	const FString Endpoint = FString::Printf(
		TEXT("/api/v1/worlds/%s/ratings?page=%d&per_page=%d"),
		*WorldId,
		FMath::Max(1, Page),
		FMath::Clamp(PerPage, 1, 100));

	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), Endpoint);

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWPaginatedRatings PaginatedRatings;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				int32 Total = 0, PageNum = 0, PerPageNum = 0, Pages = 0;
				const TArray<TSharedPtr<FJsonValue>>* ItemsArray = nullptr;

				if (ParsePaginationEnvelope(Json, Total, PageNum, PerPageNum, Pages, ItemsArray) && ItemsArray)
				{
					PaginatedRatings.Total = Total;
					PaginatedRatings.Page = PageNum;
					PaginatedRatings.PerPage = PerPageNum;
					PaginatedRatings.Pages = Pages;

					for (const auto& ItemVal : *ItemsArray)
					{
						const TSharedPtr<FJsonObject>* ItemObj = nullptr;
						if (ItemVal->TryGetObject(ItemObj))
						{
							PaginatedRatings.Items.Add(ParseRatingInfo(*ItemObj));
						}
					}
				}
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, PaginatedRatings);
	});
}

void UUWWorldsServiceClient::FetchRatingAggregate(const FString& WorldId, FOnRatingAggregateFetched OnComplete)
{
	const FString Endpoint = FString::Printf(TEXT("/api/v1/worlds/%s/ratings/aggregate"), *WorldId);
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), Endpoint);

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWRatingAggregate Aggregate;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				double AvgVal = 0;
				if (Json->TryGetNumberField(TEXT("average"), AvgVal))
				{
					Aggregate.Average = static_cast<float>(AvgVal);
				}

				double CountVal = 0;
				if (Json->TryGetNumberField(TEXT("count"), CountVal))
				{
					Aggregate.Count = static_cast<int32>(CountVal);
				}

				// distribution is a dict: {"1": 5, "2": 3, "3": 10, "4": 20, "5": 15}
				// Convert to a 5-element array indexed 0-4 (for scores 1-5)
				const TSharedPtr<FJsonObject>* DistObj = nullptr;
				if (Json->TryGetObjectField(TEXT("distribution"), DistObj))
				{
					Aggregate.Distribution.SetNum(5);
					for (int32 i = 1; i <= 5; ++i)
					{
						double DistVal = 0;
						if ((*DistObj)->TryGetNumberField(FString::FromInt(i), DistVal))
						{
							Aggregate.Distribution[i - 1] = static_cast<int32>(DistVal);
						}
						else
						{
							Aggregate.Distribution[i - 1] = 0;
						}
					}
				}
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, Aggregate);
	});
}

// ========================================================================
// Favorites
// ========================================================================

void UUWWorldsServiceClient::ToggleFavorite(const FString& WorldId, FOnFavoriteToggled OnComplete)
{
	const FString Endpoint = FString::Printf(TEXT("/api/v1/worlds/%s/favorite"), *WorldId);
	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("POST"), Endpoint);
	Request->SetContentAsString(TEXT("{}"));

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWFavoriteResult Favorite;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				Json->TryGetBoolField(TEXT("is_favorited"), Favorite.bIsFavorited);
				Favorite.WorldId = Json->GetStringField(TEXT("world_id"));
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, Favorite);
	});
}

void UUWWorldsServiceClient::FetchFavorites(int32 Page, int32 PerPage, FOnFavoriteWorldsFetched OnComplete)
{
	const FString Endpoint = FString::Printf(
		TEXT("/api/v1/me/favorites?page=%d&per_page=%d"),
		FMath::Max(1, Page),
		FMath::Clamp(PerPage, 1, 100));

	TSharedRef<IHttpRequest> Request = CreateRequest(TEXT("GET"), Endpoint);

	SendRequest(Request, [OnComplete](TSharedPtr<IHttpResponse> Response, bool bSuccess)
	{
		FUWApiResult ApiResult = MakeApiResult(Response, bSuccess);
		FUWPaginatedWorlds PaginatedWorlds;

		if (ApiResult.bSuccess)
		{
			TSharedPtr<FJsonObject> Json = ParseJsonResponse(Response);
			if (Json.IsValid())
			{
				int32 Total = 0, PageNum = 0, PerPageNum = 0, Pages = 0;
				const TArray<TSharedPtr<FJsonValue>>* ItemsArray = nullptr;

				if (ParsePaginationEnvelope(Json, Total, PageNum, PerPageNum, Pages, ItemsArray) && ItemsArray)
				{
					PaginatedWorlds.Total = Total;
					PaginatedWorlds.Page = PageNum;
					PaginatedWorlds.PerPage = PerPageNum;
					PaginatedWorlds.Pages = Pages;

					for (const auto& ItemVal : *ItemsArray)
					{
						const TSharedPtr<FJsonObject>* ItemObj = nullptr;
						if (ItemVal->TryGetObject(ItemObj))
						{
							PaginatedWorlds.Items.Add(ParseWorldInfo(*ItemObj));
						}
					}
				}
			}
			else
			{
				ApiResult.bSuccess = false;
				ApiResult.ErrorMessage = TEXT("Failed to parse JSON response");
			}
		}

		OnComplete.ExecuteIfBound(ApiResult, PaginatedWorlds);
	});
}
