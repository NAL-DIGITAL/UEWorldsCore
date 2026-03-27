// UWPaymentClient.cpp
#include "Economy/UWPaymentClient.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"

void UUWPaymentClient::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Default to localhost; override via CVar or config
	WorldsServiceUrl = TEXT("http://localhost:8001");

	// Check CVar override
	static const auto* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("uw.WorldsServiceUrl"));
	if (CVar)
	{
		WorldsServiceUrl = CVar->GetString();
	}
}

void UUWPaymentClient::Donate(const FString& WorldId, float Amount, const FString& Message, FOnPaymentComplete Callback)
{
	TSharedPtr<FJsonObject> Json = MakeShareable(new FJsonObject);
	Json->SetStringField(TEXT("world_id"), WorldId);
	Json->SetNumberField(TEXT("amount"), Amount);
	if (!Message.IsEmpty())
	{
		Json->SetStringField(TEXT("message"), Message);
	}

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Json.ToSharedRef(), Writer);

	SendPaymentRequest(TEXT("/api/v1/payments/donate"), Body, Callback);
}

void UUWPaymentClient::Purchase(const FString& WorldId, const FString& ActorId, const FString& ItemId, float Price, FOnPaymentComplete Callback)
{
	// Price is NOT sent to server — server looks up authoritative price by item_id
	// to prevent client-side price manipulation. The Price parameter is retained in the
	// method signature for local UI display and client-side validation only.

	TSharedPtr<FJsonObject> Json = MakeShareable(new FJsonObject);
	Json->SetStringField(TEXT("world_id"), WorldId);
	Json->SetStringField(TEXT("actor_id"), ActorId);
	if (!ItemId.IsEmpty())
	{
		Json->SetStringField(TEXT("item_id"), ItemId);
	}

	FString Body;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
	FJsonSerializer::Serialize(Json.ToSharedRef(), Writer);

	SendPaymentRequest(TEXT("/api/v1/payments/purchase"), Body, Callback);
}

void UUWPaymentClient::SetAuthToken(const FString& Token)
{
	AuthToken = Token;
}

void UUWPaymentClient::GetSpendLimits(TFunction<void(float, float, float)> Callback)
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
		[Callback](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bSuccess)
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
				Callback(
					Json->GetNumberField(TEXT("daily_limit")),
					Json->GetNumberField(TEXT("spent_today")),
					Json->GetNumberField(TEXT("remaining")));
			}
			else
			{
				Callback(0, 0, 0);
			}
		});

	Request->ProcessRequest();
}

void UUWPaymentClient::SendPaymentRequest(const FString& Endpoint, const FString& JsonBody, FOnPaymentComplete Callback)
{
	const FString Url = WorldsServiceUrl + Endpoint;

	TSharedRef<IHttpRequest> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(Url);
	Request->SetVerb(TEXT("POST"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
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
		[Callback](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bSuccess)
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
