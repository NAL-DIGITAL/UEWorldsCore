// UWPaymentConfirmWidget.cpp
#include "Widgets/UWPaymentConfirmWidget.h"

void UUWPaymentConfirmWidget::SetupConfirmation(float Amount, const FText& RecipientName, const FText& Description)
{
	PendingAmount = Amount;
	PendingRecipient = RecipientName;
	PendingDescription = Description;
}

void UUWPaymentConfirmWidget::Confirm()
{
	OnConfirmed.Broadcast(PendingAmount);
	DeactivateWidget();
}

void UUWPaymentConfirmWidget::Cancel()
{
	OnCancelled.Broadcast();
	DeactivateWidget();
}
