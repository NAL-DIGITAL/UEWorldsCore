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
 */
UCLASS()
class UEWORLDSCORE_API UUWPaymentClient : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** Donate credits to a world owner */
	void Donate(const FString& WorldId, float Amount, const FString& Message, FOnPaymentComplete Callback);

	/** Purchase access or item */
	void Purchase(const FString& WorldId, const FString& ActorId, const FString& ItemId, float Price, FOnPaymentComplete Callback);

	/** Get remaining daily spend limit */
	void GetSpendLimits(TFunction<void(float DailyLimit, float SpentToday, float Remaining)> Callback);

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

	/** Send HTTP POST and parse PaymentResponse */
	void SendPaymentRequest(const FString& Endpoint, const FString& JsonBody, FOnPaymentComplete Callback);
};
