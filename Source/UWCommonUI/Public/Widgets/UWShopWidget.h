// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/UWAsyncContentWidget.h"
#include "Core/UWWorldsTypes.h"
#include "UWShopWidget.generated.h"

/**
 * Shop widget — displays purchasable items from the worlds-service economy.
 * Supports category filtering, pagination, purchasing with confirmation, and balance display.
 *
 * Usage:
 *   1. Widget auto-fetches items and balances on activation.
 *   2. Use SetCategory to filter (e.g., "cosmetics", "consumables"). Empty = all.
 *   3. Bind to OnShopItemsLoaded in Blueprint to populate a grid/list view.
 *   4. Call PurchaseItem — widget handles the async flow and fires OnPurchaseResult.
 */
UCLASS(Abstract, Blueprintable)
class UWCOMMONUI_API UUWShopWidget : public UUWAsyncContentWidget
{
	GENERATED_BODY()

public:
	UUWShopWidget(const FObjectInitializer& ObjectInitializer);

	// --- Browsing ---

	/** Filter by category. Empty string shows all items. Resets to page 1. */
	UFUNCTION(BlueprintCallable, Category = "UW|Shop")
	void SetCategory(const FString& Category);

	/** Fetch the next page of items (append). */
	UFUNCTION(BlueprintCallable, Category = "UW|Shop")
	void LoadNextPage();

	/** Re-fetch items from page 1. */
	UFUNCTION(BlueprintCallable, Category = "UW|Shop")
	void Refresh();

	// --- Purchasing ---

	/** Purchase an item. Fires OnPurchaseResult with success/failure. */
	UFUNCTION(BlueprintCallable, Category = "UW|Shop")
	void PurchaseItem(const FString& ItemId, const FString& CurrencyId);

	/** Refresh the player's currency balances from the service. */
	UFUNCTION(BlueprintCallable, Category = "UW|Shop")
	void RefreshBalances();

	// --- Delegates ---

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnShopItemsLoaded, const TArray<FUWShopItemInfo>&, Items);
	/** Fired when shop items arrive from the service. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Shop")
	FOnShopItemsLoaded OnShopItemsLoaded;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPurchaseResult, bool, bSuccess, const FString&, Message);
	/** Fired after a purchase attempt completes. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Shop")
	FOnPurchaseResult OnPurchaseResult;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBalancesUpdated, const TArray<FUWCurrencyBalanceInfo>&, Balances);
	/** Fired when currency balances are refreshed. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Shop")
	FOnBalancesUpdated OnBalancesUpdated;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnShopPaginationChanged, int32, CurrentPage, bool, bHasMore);
	/** Fired after every fetch so Blueprint can show/hide "Load More". */
	UPROPERTY(BlueprintAssignable, Category = "UW|Shop")
	FOnShopPaginationChanged OnShopPaginationChanged;

protected:
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;

	/** Items currently displayed. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Shop")
	TArray<FUWShopItemInfo> CurrentItems;

	/** Player's currency balances. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Shop")
	TArray<FUWCurrencyBalanceInfo> Balances;

	/** Active category filter. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Shop")
	FString CurrentCategory;

	/** Items per page. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Shop")
	int32 PageSize = 20;

private:
	int32 CurrentPage = 1;
	int32 TotalItems = 0;
	bool bAppendResults = false;

	void ExecuteItemFetch();
	void HandleShopItemsFetched(const FUWApiResult& Result, const TArray<FUWShopItemInfo>& Items);
	void HandlePurchaseComplete(const FUWApiResult& Result, const FUWPurchaseResult& PurchaseResult);
	void HandleBalancesFetched(const FUWApiResult& Result, const TArray<FUWCurrencyBalanceInfo>& InBalances);
};
