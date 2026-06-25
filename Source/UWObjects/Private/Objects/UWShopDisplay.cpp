// UWShopDisplay.cpp
#include "Objects/UWShopDisplay.h"
#include "Economy/UWEconomySettings.h"
#include "Economy/UWPaymentClient.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWItem.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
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
			TWeakObjectPtr<APlayerController> WeakBuyer(Buyer);

			PaymentClient->Purchase(
				TEXT(""), // WorldId
				GetName(), // ActorId
				FString(Item.ItemId.ToString()), // ItemId
				static_cast<int32>(FMath::RoundHalfToEven(Item.Price)), // API change: int32 (currency precision)
				FOnPaymentComplete::CreateLambda([WeakThis, CapturedIndex, WeakBuyer](bool bSuccess, const FString& TransactionId)
				{
					if (AUWShopDisplay* Shop = WeakThis.Get())
					{
						if (bSuccess)
						{
							// Grant item to buyer's inventory
							if (APlayerController* BuyerPC = WeakBuyer.Get())
							{
								if (APawn* BuyerPawn = BuyerPC->GetPawn())
								{
									if (UUWInventoryComponent* InventoryComp = BuyerPawn->FindComponentByClass<UUWInventoryComponent>())
									{
										if (Shop->Items.IsValidIndex(CapturedIndex))
										{
											const FUWDisplayItem& PurchasedDisplayItem = Shop->Items[CapturedIndex];
											UUWItem* ItemToGrant = PurchasedDisplayItem.ItemAsset.Get();

											// Lazy-load the soft pointer if not yet resolved
											if (!ItemToGrant)
											{
												ItemToGrant = PurchasedDisplayItem.ItemAsset.LoadSynchronous();
											}

											if (ItemToGrant)
											{
												InventoryComp->AddItem(ItemToGrant, 1);
												UE_LOG(LogTemp, Log, TEXT("ShopDisplay: Granted item '%s' to %s"),
													*ItemToGrant->DisplayName.ToString(), *BuyerPawn->GetName());
											}
											else
											{
												UE_LOG(LogTemp, Warning, TEXT("ShopDisplay: ItemAsset not set for display item at index %d (ItemId: %s). "
													"Set the ItemAsset field on FUWDisplayItem to grant items on purchase."),
													CapturedIndex, *PurchasedDisplayItem.ItemId.ToString());
											}
										}
									}
									else
									{
										UE_LOG(LogTemp, Warning, TEXT("ShopDisplay: Buyer pawn %s has no UWInventoryComponent — cannot grant item"),
											*BuyerPawn->GetName());
									}
								}
							}

							Shop->ClientPurchaseResult(CapturedIndex, true, FText::FromString(TEXT("Purchase successful")));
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
