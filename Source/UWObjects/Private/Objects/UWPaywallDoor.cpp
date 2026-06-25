// UWPaywallDoor.cpp
#include "Objects/UWPaywallDoor.h"
#include "Economy/UWEconomySettings.h"
#include "Economy/UWPaymentClient.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

AUWPaywallDoor::AUWPaywallDoor()
{
	bLocked = true;
	bOpenOnApproach = true;
}

void AUWPaywallDoor::BeginPlay()
{
	Super::BeginPlay();

	const UUWEconomySettings* Settings = UUWEconomySettings::Get();
	if (Settings)
	{
		Price = FMath::Clamp(Price, 0.1f, Settings->MaxPaywallDoorPrice);
	}
}

void AUWPaywallDoor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPaywallDoor, Price);
	DOREPLIFETIME(AUWPaywallDoor, PaymentDescription);
	DOREPLIFETIME(AUWPaywallDoor, PaymentRecipient);
	DOREPLIFETIME(AUWPaywallDoor, PaidPlayers);
}

void AUWPaywallDoor::NotifyActorBeginOverlap(AActor* OtherActor)
{
	HandlePlayerApproach(OtherActor);
}

void AUWPaywallDoor::HandlePlayerApproach(AActor* Player)
{
	if (!Player) return;

	const APawn* Pawn = Cast<APawn>(Player);
	if (!Pawn) return;

	const APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
	if (!PC) return;

	const FUniqueNetIdRepl& PlayerId = PC->PlayerState ? PC->PlayerState->GetUniqueId() : FUniqueNetIdRepl();

	if (HasPlayerPaid(PlayerId))
	{
		Open(Player);
	}
	// Non-paid players: door stays closed, UI widget shows payment prompt (Blueprint event)
}

bool AUWPaywallDoor::HasPlayerPaid(const FUniqueNetIdRepl& PlayerId) const
{
	return PaidPlayers.ContainsByPredicate([&PlayerId](const FUniqueNetIdRepl& Id)
	{
		return Id == PlayerId;
	});
}

void AUWPaywallDoor::MarkPlayerPaid(const FUniqueNetIdRepl& PlayerId)
{
	if (!HasAuthority()) return;
	if (HasPlayerPaid(PlayerId)) return;

	PaidPlayers.Add(PlayerId);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWPaywallDoor, PaidPlayers, this);
}

void AUWPaywallDoor::ServerRequestPayment_Implementation(APlayerController* PayingPlayer)
{
	if (!PayingPlayer) return;

	const FUniqueNetIdRepl& PlayerId = PayingPlayer->PlayerState ? PayingPlayer->PlayerState->GetUniqueId() : FUniqueNetIdRepl();

	if (HasPlayerPaid(PlayerId))
	{
		ClientPaymentResult(true, FText::FromString(TEXT("Already paid")));
		return;
	}

	// Get payment client and process purchase
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UUWPaymentClient* PaymentClient = GI->GetSubsystem<UUWPaymentClient>())
		{
			// Capture weak refs for async callback safety
			TWeakObjectPtr<AUWPaywallDoor> WeakThis(this);
			FUniqueNetIdRepl CapturedPlayerId = PlayerId;

			PaymentClient->Purchase(
				TEXT(""), // WorldId — resolved by worlds-service from session context
				GetName(), // ActorId
				TEXT(""), // No item — this is access purchase
				static_cast<int32>(FMath::RoundHalfToEven(Price)), // API change: int32 (currency precision)
				FOnPaymentComplete::CreateLambda([WeakThis, CapturedPlayerId](bool bSuccess, const FString& TransactionId)
				{
					if (AUWPaywallDoor* Door = WeakThis.Get())
					{
						if (bSuccess)
						{
							Door->MarkPlayerPaid(CapturedPlayerId);
							Door->ClientPaymentResult(true, FText::FromString(TEXT("Payment successful")));
						}
						else
						{
							Door->ClientPaymentResult(false, FText::FromString(TEXT("Payment failed")));
						}
					}
				}));
			return; // Wait for async callback
		}
	}

	// Fallback if no payment client available
	ClientPaymentResult(false, FText::FromString(TEXT("Payment service unavailable")));
}

void AUWPaywallDoor::ClientPaymentResult_Implementation(bool bSuccess, const FText& Message)
{
	// Blueprint-implementable: show success/failure UI
}
