// UWPaymentClient.h
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWPaymentClient.generated.h"

DECLARE_DELEGATE_TwoParams(FOnPaymentComplete, bool /* bSuccess */, const FString& /* TransactionId */);

/**
 * HTTP client for credit payments via worlds-service proxy.
 * All payment operations go through worlds-service (not direct to nal-users)
 * for server-side price validation and fraud prevention.
 *
 * Base URL precedence (highest first):
 *   1. CVar `uw.WorldsServiceBaseUrl`
 *   2. INI [/Script/UEWorldsCore.UWWorldsServiceClient] BaseUrl (shared with the main client)
 *   3. Hard-coded default http://localhost:8000
 */
UCLASS()
class UEWORLDSCORE_API UUWPaymentClient : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// API change: float Amount -> int32 Amount (currency precision; all currency is integer).
	/** Donate credits to a world owner. Amount is in whole credits (integer). */
	void Donate(const FString& WorldId, int32 Amount, const FString& Message, FOnPaymentComplete Callback);

	// API change: float Price -> int32 Price (currency precision; client value is display-only — backend authoritative).
	/** Purchase access or item. Price is client-side display value only (server is authoritative). */
	void Purchase(const FString& WorldId, const FString& ActorId, const FString& ItemId, int32 Price, FOnPaymentComplete Callback);

	// API change: float spend-limit fields -> int32 (currency is integer-only).
	/** Get remaining daily spend limit (all values in whole credits). */
	void GetSpendLimits(TFunction<void(int32 DailyLimit, int32 SpentToday, int32 Remaining)> Callback);

	/** Set the Bearer token used for all payment requests */
	UFUNCTION(BlueprintCallable, Category = "UW|Payment")
	void SetAuthToken(const FString& Token);

	/** Get the current auth token */
	UFUNCTION(BlueprintPure, Category = "UW|Payment")
	const FString& GetAuthToken() const { return AuthToken; }

private:
	/** Base URL for worlds-service */
	FString WorldsServiceUrl;

	/** Bearer token for Authorization header */
	UPROPERTY()
	FString AuthToken;

	/**
	 * Send HTTP POST with Idempotency-Key header and parse PaymentResponse.
	 * `IdempotencyKey` is also injected into the JSON body by the caller.
	 */
	void SendPaymentRequest(
		const FString& Endpoint,
		const FString& JsonBody,
		const FString& IdempotencyKey,
		FOnPaymentComplete Callback);
};
