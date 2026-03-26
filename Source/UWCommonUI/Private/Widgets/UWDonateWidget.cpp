// UWDonateWidget.cpp
#include "Widgets/UWDonateWidget.h"
#include "Economy/UWEconomySettings.h"
#include "Economy/UWPaymentClient.h"

void UUWDonateWidget::SetDonationTarget(const FText& InOwnerDisplayName, const FString& InOwnerUsername)
{
	OwnerDisplayName = InOwnerDisplayName;
	OwnerUsername = InOwnerUsername;
}

void UUWDonateWidget::InitiateDonation(float Amount)
{
	const UUWEconomySettings* Settings = UUWEconomySettings::Get();
	if (Settings)
	{
		Amount = FMath::Clamp(Amount, 1.0f, Settings->MaxDonationAmount);
	}

	// Confirmation is handled by Blueprint (creates UWPaymentConfirmWidget)
	// For C++ consumers, go directly
	OnDonationConfirmed(Amount);
}

void UUWDonateWidget::OnDonationConfirmed(float Amount)
{
	ProcessDonation(Amount);
}

void UUWDonateWidget::ProcessDonation(float Amount)
{
	if (const UGameInstance* GI = GetWorld() ? GetWorld()->GetGameInstance() : nullptr)
	{
		if (UUWPaymentClient* PaymentClient = GI->GetSubsystem<UUWPaymentClient>())
		{
			PaymentClient->Donate(
				TEXT(""), // WorldId — resolved from session
				Amount,
				TEXT(""), // Optional message
				FOnPaymentComplete::CreateLambda([](bool bSuccess, const FString& TransactionId)
				{
					if (bSuccess)
					{
						UE_LOG(LogTemp, Log, TEXT("UWDonate: Donation successful, tx=%s"), *TransactionId);
						// TODO: broadcast UW.Social.Donation via GameplayMessageRouter
					}
					else
					{
						UE_LOG(LogTemp, Warning, TEXT("UWDonate: Donation failed"));
					}
				}));
			return;
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("UWDonate: Payment service unavailable"));
}
