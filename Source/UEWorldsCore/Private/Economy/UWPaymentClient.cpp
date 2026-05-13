// UWPaymentClient.cpp
#include "Economy/UWPaymentClient.h"
#include "Network/UWHttpClientUtils.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/ConfigCacheIni.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"

void UUWPaymentClient::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Default to FastAPI dev port. NOTE: previously 8001/8090 — both wrong:
	//   - 8090 collides with UWEditorHttpServer.
	//   - 8001 was an arbitrary number; FastAPI default is 8000.
	WorldsServiceUrl = TEXT("http://localhost:8000");

	// Share config with UWWorldsServiceClient: INI key BaseUrl in the same section.
	{
		FString IniValue;
		if (GConfig && GConfig->GetString(
			TEXT("/Script/UEWorldsCore.UWWorldsServiceClient"),
			TEXT("BaseUrl"),
			IniValue,
			GGameIni)
			&& !IniValue.IsEmpty())
		{
			WorldsServiceUrl = IniValue;
		}
	}

	// CVar override (renamed: uw.WorldsServiceUrl -> uw.WorldsServiceBaseUrl).
	static const auto* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("uw.WorldsServiceBaseUrl"));
	if (CVar)
	{
		const FString CvarValue = CVar->GetString();
		if (!CvarValue.IsEmpty())
		{
			WorldsServiceUrl = CvarValue;
		}
	}

	// Strip trailing slash
	if (WorldsServiceUrl.EndsWith(TEXT("/")))
	{
		WorldsServiceUrl.LeftChopInline(1);
	}
}

// API change: float Amount -> int32 Amount (currency precision)
void UUWPaymentClient::Donate(const FString& WorldId, int32 Amount, const FString& Message, FOnPaymentComplete Callback)
{
	const FString IdemKey = UW::Http::GenerateIdempotencyKey();

	TSharedPtr<FJsonObject> Json = MakeShareable(new FJsonObject);
	Json->SetStringField(TEXT("world_id"), WorldId);
	Json->SetNumberField(TEXT("amount"), Amount);
	Json->SetStringField(TEXT("idempotency_key"), IdemKey);
	if (!Message.IsEmpty())
	{
		Json->SetStringField(TEXT("message"), Message);
	}

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Json.ToSharedRef(), Writer);

	SendPaymentRequest(TEXT("/api/v1/payments/donate"), Body, IdemKey, Callback);
}

// API change: float Price -> int32 Price (currency precision)
void UUWPaymentClient::Purchase(const FString& WorldId, const FString& ActorId, const FString& ItemId, int32 Price, FOnPaymentComplete Callback)
{
	// Price is NOT sent to server — server looks up authoritative price by item_id
	// to prevent client-side price manipulation. The Price parameter is retained in the
	// method signature for local UI display and client-side validation only.
	(void)Price; // unused; intentional — server-authoritative pricing

	const FString IdemKey = UW::Http::GenerateIdempotencyKey();

	TSharedPtr<FJsonObject> Json = MakeShareable(new FJsonObject);
	Json->SetStringField(TEXT("world_id"), WorldId);
	Json->SetStringField(TEXT("actor_id"), ActorId);
	Json->SetStringField(TEXT("idempotency_key"), IdemKey);
	if (!ItemId.IsEmpty())
	{
		Json->SetStringField(TEXT("item_id"), ItemId);
	}

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Json.ToSharedRef(), Writer);

	SendPaymentRequest(TEXT("/api/v1/payments/purchase"), Body, IdemKey, Callback);
}

void UUWPaymentClient::SetAuthToken(const FString& Token)
{
	AuthToken = Token;
}

// API change: float DailyLimit/SpentToday/Remaining -> int32 (currency precision)
void UUWPaymentClient::GetSpendLimits(TFunction<void(int32, int32, int32)> Callback)
{
	const FString Url = WorldsServiceUrl + TEXT("/api/v1/payments/limits");

	TSharedRef<IHttpRequest> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("GET"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));

	if (AuthToken.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWPaymentClient: AuthToken is empty — sending request without Authorization header (dev/testing mode)"));
	}
	else
	{
		Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *AuthToken));
	}

	Request->OnProcessRequestComplete().BindLambda(
		[Callback](FHttpRequestPtr /*Req*/, FHttpResponsePtr Resp, bool bSuccess)
		{
			if (!bSuccess || !Resp.IsValid() || Resp->GetResponseCode() != 200)
			{
				Callback(0, 0, 0);
				return;
			}

			TSharedPtr<FJsonObject> Json;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, Json) && Json.IsValid())
			{
				// Defensive round-half-to-even — values must be integer credits.
				auto AsInt = [&](const TCHAR* Field) -> int32
				{
					double V = 0.0;
					if (!Json->TryGetNumberField(Field, V))
					{
						return 0;
					}
					const double Fractional = FMath::Abs(V - FMath::TruncToDouble(V));
					if (Fractional > KINDA_SMALL_NUMBER)
					{
						UE_LOG(LogTemp, Warning,
							TEXT("UWPaymentClient::GetSpendLimits: field '%s' had fractional part (%f) — rounding half-to-even."),
							Field, V);
					}
					return static_cast<int32>(FMath::RoundHalfToEven(V));
				};

				Callback(
					AsInt(TEXT("daily_limit")),
					AsInt(TEXT("spent_today")),
					AsInt(TEXT("remaining")));
			}
			else
			{
				Callback(0, 0, 0);
			}
		});

	Request->ProcessRequest();
}

void UUWPaymentClient::SendPaymentRequest(
	const FString& Endpoint,
	const FString& JsonBody,
	const FString& IdempotencyKey,
	FOnPaymentComplete Callback)
{
	const FString Url = WorldsServiceUrl + Endpoint;

	TSharedRef<IHttpRequest> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	if (!IdempotencyKey.IsEmpty())
	{
		Request->SetHeader(TEXT("Idempotency-Key"), IdempotencyKey);
	}
	Request->SetContentAsString(JsonBody);

	if (AuthToken.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWPaymentClient: AuthToken is empty — sending request without Authorization header (dev/testing mode)"));
	}
	else
	{
		Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *AuthToken));
	}

	Request->OnProcessRequestComplete().BindLambda(
		[Callback](FHttpRequestPtr /*Req*/, FHttpResponsePtr Resp, bool bSuccess)
		{
			if (!bSuccess || !Resp.IsValid())
			{
				Callback.ExecuteIfBound(false, FString());
				return;
			}

			TSharedPtr<FJsonObject> Json;
			TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());
			if (FJsonSerializer::Deserialize(Reader, Json) && Json.IsValid())
			{
				const bool bPaymentSuccess = Json->GetBoolField(TEXT("success"));
				const FString TransactionId = Json->GetStringField(TEXT("transaction_id"));
				Callback.ExecuteIfBound(bPaymentSuccess, TransactionId);
			}
			else
			{
				Callback.ExecuteIfBound(false, FString());
			}
		});

	Request->ProcessRequest();
}
