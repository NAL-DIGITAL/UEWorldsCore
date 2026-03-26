// UWShopDisplay.cpp
#include "Objects/UWShopDisplay.h"
#include "Economy/UWEconomySettings.h"
#include "Economy/UWPaymentClient.h"
#include "Net/UnrealNetwork.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"

AUWShopDisplay::AUWShopDisplay()
{
	DisplayMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DisplayMesh"));
	SetRootComponent(DisplayMeshComponent);

	DisplaySkelMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("DisplaySkelMesh"));
	DisplaySkelMeshComponent->SetupAttachment(GetRootComponent());
	DisplaySkelMeshComponent->SetVisibility(false);
}

void AUWShopDisplay::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWShopDisplay, Items);
	DOREPLIFETIME(AUWShopDisplay, ShopOwner);
	DOREPLIFETIME(AUWShopDisplay, CurrentDisplayIndex);
}

void AUWShopDisplay::NextItem()
{
	if (Items.Num() == 0) return;
	CurrentDisplayIndex = (CurrentDisplayIndex + 1) % Items.Num();
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWShopDisplay, CurrentDisplayIndex, this);
}

void AUWShopDisplay::PreviousItem()
{
	if (Items.Num() == 0) return;
	CurrentDisplayIndex = (CurrentDisplayIndex - 1 + Items.Num()) % Items.Num();
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWShopDisplay, CurrentDisplayIndex, this);
}

void AUWShopDisplay::ServerPurchaseItem_Implementation(APlayerController* Buyer, int32 ItemIndex)
{
	if (!Buyer || !Items.IsValidIndex(ItemIndex)) return;

	const FUWDisplayItem& Item = Items[ItemIndex];

	const UUWEconomySettings* Settings = UUWEconomySettings::Get();
	if (Settings && Item.Price > Settings->MaxShopItemPrice)
	{
		ClientPurchaseResult(ItemIndex, false, FText::FromString(TEXT("Item price exceeds limit")));
		return;
	}

	// Get payment client and process purchase
	if (UGameInstance* GI = GetGameInstance())
	{
		if (UUWPaymentClient* PaymentClient = GI->GetSubsystem<UUWPaymentClient>())
		{
			TWeakObjectPtr<AUWShopDisplay> WeakThis(this);
			int32 CapturedIndex = ItemIndex;

			PaymentClient->Purchase(
				TEXT(""), // WorldId
				GetName(), // ActorId
				FString(Item.ItemId.ToString()), // ItemId
				Item.Price,
				FOnPaymentComplete::CreateLambda([WeakThis, CapturedIndex](bool bSuccess, const FString& TransactionId)
				{
					if (AUWShopDisplay* Shop = WeakThis.Get())
					{
						if (bSuccess)
						{
							Shop->ClientPurchaseResult(CapturedIndex, true, FText::FromString(TEXT("Purchase successful")));
							// TODO: grant item to buyer's inventory via UWInventoryComponent
						}
						else
						{
							Shop->ClientPurchaseResult(CapturedIndex, false, FText::FromString(TEXT("Purchase failed")));
						}
					}
				}));
			return;
		}
	}

	ClientPurchaseResult(ItemIndex, false, FText::FromString(TEXT("Payment service unavailable")));
}

void AUWShopDisplay::ClientPurchaseResult_Implementation(int32 ItemIndex, bool bSuccess, const FText& Message)
{
	// Blueprint-implementable: show success/failure UI
}
