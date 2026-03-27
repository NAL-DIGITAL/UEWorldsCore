// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/UWAsyncContentWidget.h"
#include "Core/UWWorldsTypes.h"
#include "UWDailyRewardWidget.generated.h"

/**
 * Daily reward widget — shows the player's login streak and claimable reward.
 * Fetches reward info on activation, allows one-click claiming.
 *
 * Usage:
 *   1. Widget auto-fetches daily reward status on activation.
 *   2. Bind to OnRewardInfoLoaded to display streak, reward amount, and claim availability.
 *   3. Player taps ClaimReward. Widget fires OnRewardClaimed with success/failure.
 *   4. After claiming, balances are refreshed and OnBalancesUpdated fires.
 */
UCLASS(Abstract, Blueprintable)
class UWCOMMONUI_API UUWDailyRewardWidget : public UUWAsyncContentWidget
{
	GENERATED_BODY()

public:
	UUWDailyRewardWidget(const FObjectInitializer& ObjectInitializer);

	// --- Actions ---

	/** Claim today's reward. No-op if already claimed. */
	UFUNCTION(BlueprintCallable, Category = "UW|DailyReward")
	void ClaimReward();

	/** Re-fetch the daily reward status from the service. */
	UFUNCTION(BlueprintCallable, Category = "UW|DailyReward")
	void Refresh();

	// --- Delegates ---

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRewardStatusLoaded, const FUWDailyRewardStatus&, RewardStatus);
	/** Fired when the reward status arrives from the service. */
	UPROPERTY(BlueprintAssignable, Category = "UW|DailyReward")
	FOnRewardStatusLoaded OnRewardStatusLoaded;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRewardClaimed, bool, bSuccess, const FString&, Message);
	/** Fired after a claim attempt. */
	UPROPERTY(BlueprintAssignable, Category = "UW|DailyReward")
	FOnRewardClaimed OnRewardClaimed;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDailyBalancesUpdated, const TArray<FUWCurrencyBalanceInfo>&, Balances);
	/** Fired when balances are refreshed after a successful claim. */
	UPROPERTY(BlueprintAssignable, Category = "UW|DailyReward")
	FOnDailyBalancesUpdated OnBalancesUpdated;

protected:
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;

	/** Current daily reward status. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|DailyReward")
	FUWDailyRewardStatus RewardStatus;

	/** Last claimed reward info. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|DailyReward")
	FUWDailyRewardInfo LastClaimedReward;

	/** Current streak day. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|DailyReward")
	int32 CurrentStreak = 0;

	/** Whether today's reward has already been claimed. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|DailyReward")
	bool bAlreadyClaimed = false;

	/** Player's current balances (refreshed after claim). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|DailyReward")
	TArray<FUWCurrencyBalanceInfo> Balances;

private:
	void FetchRewardInfo();
	void HandleRewardStatusFetched(const FUWApiResult& Result, const FUWDailyRewardStatus& Status);
	void HandleRewardClaimed(const FUWApiResult& Result, const FUWDailyRewardInfo& ClaimedReward);
	void HandleBalancesFetched(const FUWApiResult& Result, const TArray<FUWCurrencyBalanceInfo>& InBalances);
};
