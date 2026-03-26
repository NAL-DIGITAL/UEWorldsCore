// UWPaymentConfirmWidget.h
#pragma once

#include "CoreMinimal.h"
#include "CommonActivatableWidget.h"
#include "UWPaymentConfirmWidget.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPaymentConfirmed, float, Amount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPaymentCancelled);

/**
 * Confirmation dialog shown before any credit transaction.
 * Shows: amount, recipient, description. Requires explicit confirm.
 */
UCLASS(Abstract, Blueprintable)
class UWCOMMONUI_API UUWPaymentConfirmWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	/** Set up the confirmation details */
	UFUNCTION(BlueprintCallable, Category = "Payment")
	void SetupConfirmation(float Amount, const FText& RecipientName, const FText& Description);

	UPROPERTY(BlueprintAssignable)
	FOnPaymentConfirmed OnConfirmed;

	UPROPERTY(BlueprintAssignable)
	FOnPaymentCancelled OnCancelled;

protected:
	/** Called when user confirms — fire delegate then deactivate */
	UFUNCTION(BlueprintCallable, Category = "Payment")
	void Confirm();

	/** Called when user cancels — fire delegate then deactivate */
	UFUNCTION(BlueprintCallable, Category = "Payment")
	void Cancel();

	UPROPERTY(BlueprintReadOnly, Category = "Payment")
	float PendingAmount = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Payment")
	FText PendingRecipient;

	UPROPERTY(BlueprintReadOnly, Category = "Payment")
	FText PendingDescription;
};
