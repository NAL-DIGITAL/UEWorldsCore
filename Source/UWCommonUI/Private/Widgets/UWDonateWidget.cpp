// UWDonateWidget.cpp
#include "Widgets/UWDonateWidget.h"
#include "Economy/UWEconomySettings.h"
#include "Economy/UWPaymentClient.h"
#include "Core/UWGameplayMessageSubsystem.h"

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
			// Capture widget state for the async callback
			TWeakObjectPtr<UUWDonateWidget> WeakThis(this);
			const FString CapturedOwnerUsername = OwnerUsername;
			const FText CapturedOwnerDisplayName = OwnerDisplayName;

			PaymentClient->Donate(
				TEXT(""), // WorldId — resolved from session
				static_cast<int32>(FMath::RoundHalfToEven(Amount)), // API change: int32 (currency precision)
				TEXT(""), // Optional message
				FOnPaymentComplete::CreateLambda(
					[WeakThis, CapturedOwnerUsername, CapturedOwnerDisplayName, Amount]
					(bool bSuccess, const FString& TransactionId)
				{
					if (bSuccess)
					{
						UE_LOG(LogTemp, Log, TEXT("UWDonate: Donation successful, tx=%s"), *TransactionId);

						// Broadcast UW.Social.Donation via GameplayMessageRouter
						if (WeakThis.IsValid())
						{
							if (UUWGameplayMessageSubsystem* MsgSys = UUWGameplayMessageSubsystem::Get(WeakThis.Get()))
							{
								FGameplayTag DonationChannel = FGameplayTag::RequestGameplayTag(
									FName("UW.Social.Donation"), false);

								if (DonationChannel.IsValid())
								{
									FUWGameplayMessage Msg;
									Msg.Channel = DonationChannel;
									Msg.Value = Amount;
									Msg.Metadata.Add(FName("TransactionId"), TransactionId);
									Msg.Metadata.Add(FName("RecipientUsername"), CapturedOwnerUsername);
									Msg.Metadata.Add(FName("RecipientDisplayName"), CapturedOwnerDisplayName.ToString());

									MsgSys->BroadcastMessage(DonationChannel, Msg);
								}
							}
						}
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
