// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWShopWidget.h"
#include "Network/UWWorldsServiceClient.h"
#include "UWCommonUI.h"

UUWShopWidget::UUWShopWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// --- Activation ---

void UUWShopWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	CurrentPage = 1;
	bAppendResults = false;
	ExecuteItemFetch();
	RefreshBalances();
}

void UUWShopWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
}

// --- Browsing ---

void UUWShopWidget::SetCategory(const FString& Category)
{
	CurrentCategory = Category;
	CurrentPage = 1;
	bAppendResults = false;
	ExecuteItemFetch();
}

void UUWShopWidget::LoadNextPage()
{
	if (bIsLoading)
	{
		return;
	}

	if (CurrentItems.Num() >= TotalItems && TotalItems > 0)
	{
		return;
	}

	CurrentPage++;
	bAppendResults = true;
	ExecuteItemFetch();
}

void UUWShopWidget::Refresh()
{
	CurrentPage = 1;
	bAppendResults = false;
	ExecuteItemFetch();
	RefreshBalances();
}

// --- Purchasing ---

void UUWShopWidget::PurchaseItem(const FString& ItemId, const FString& CurrencyId)
{
	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		OnPurchaseResult.Broadcast(false, TEXT("Service unavailable."));
		return;
	}

	SetLoading(true);

	Client->PurchaseItem(
		ItemId,
		CurrencyId,
		1, // Quantity
		UUWWorldsServiceClient::FOnPurchaseComplete::CreateUObject(this, &UUWShopWidget::HandlePurchaseComplete));
}

void UUWShopWidget::RefreshBalances()
{
	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		UE_LOG(LogUWCommonUI, Warning, TEXT("UWShop: Service client unavailable for RefreshBalances"));
		return;
	}

	Client->FetchBalances(
		UUWWorldsServiceClient::FOnBalancesFetched::CreateUObject(this, &UUWShopWidget::HandleBalancesFetched));
}

// --- Internal ---

void UUWShopWidget::ExecuteItemFetch()
{
	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		SetError(TEXT("Service unavailable. Please try again later."));
		return;
	}

	SetLoading(true);

	Client->FetchShopItems(
		CurrentCategory,
		false, // bFeaturedOnly
		UUWWorldsServiceClient::FOnShopItemsFetched::CreateUObject(this, &UUWShopWidget::HandleShopItemsFetched));
}

void UUWShopWidget::HandleShopItemsFetched(const FUWApiResult& Result, const TArray<FUWShopItemInfo>& Items)
{
	SetLoading(false);

	if (!Result.bSuccess)
	{
		SetError(Result.ErrorMessage);
		return;
	}

	ClearError();
	TotalItems = Items.Num();
	CurrentItems = Items;

	SetEmpty(CurrentItems.Num() == 0);
	OnShopItemsLoaded.Broadcast(CurrentItems);
}

void UUWShopWidget::HandlePurchaseComplete(const FUWApiResult& Result, const FUWPurchaseResult& PurchaseResult)
{
	SetLoading(false);

	if (Result.bSuccess)
	{
		FString Message = FString::Printf(TEXT("Purchased %s (x%d) for %d %s. New balance: %d."),
			*PurchaseResult.ItemId, PurchaseResult.Quantity, PurchaseResult.Cost,
			*PurchaseResult.CurrencyId, PurchaseResult.NewBalance);
		OnPurchaseResult.Broadcast(true, Message);

		// Refresh balances after successful purchase so the UI stays in sync
		RefreshBalances();
	}
	else
	{
		OnPurchaseResult.Broadcast(false, Result.ErrorMessage);
	}
}

void UUWShopWidget::HandleBalancesFetched(const FUWApiResult& Result, const TArray<FUWCurrencyBalanceInfo>& InBalances)
{
	if (!Result.bSuccess)
	{
		UE_LOG(LogUWCommonUI, Warning, TEXT("UWShop: Failed to fetch balances: %s"), *Result.ErrorMessage);
		return;
	}

	Balances = InBalances;
	OnBalancesUpdated.Broadcast(Balances);
}
