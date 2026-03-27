// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWDailyRewardWidget.h"
#include "Network/UWWorldsServiceClient.h"
#include "UWCommonUI.h"

UUWDailyRewardWidget::UUWDailyRewardWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// --- Activation ---

void UUWDailyRewardWidget::NativeOnActivated()
{
	Super::NativeOnActivated();
	FetchRewardInfo();
}

void UUWDailyRewardWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
}

// --- Actions ---

void UUWDailyRewardWidget::ClaimReward()
{
	if (bAlreadyClaimed)
	{
		OnRewardClaimed.Broadcast(false, TEXT("Today's reward has already been claimed."));
		return;
	}

	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		OnRewardClaimed.Broadcast(false, TEXT("Service unavailable."));
		return;
	}

	SetLoading(true);

	Client->ClaimDailyReward(
		UUWWorldsServiceClient::FOnDailyRewardClaimed::CreateUObject(this, &UUWDailyRewardWidget::HandleRewardClaimed));
}

void UUWDailyRewardWidget::Refresh()
{
	FetchRewardInfo();
}

// --- Internal ---

void UUWDailyRewardWidget::FetchRewardInfo()
{
	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		SetError(TEXT("Service unavailable. Please try again later."));
		return;
	}

	SetLoading(true);

	// Fetch both reward status and current balances in parallel
	Client->FetchDailyRewardStatus(
		UUWWorldsServiceClient::FOnDailyRewardStatusFetched::CreateUObject(this, &UUWDailyRewardWidget::HandleRewardStatusFetched));

	Client->FetchBalances(
		UUWWorldsServiceClient::FOnBalancesFetched::CreateUObject(this, &UUWDailyRewardWidget::HandleBalancesFetched));
}

void UUWDailyRewardWidget::HandleRewardStatusFetched(const FUWApiResult& Result, const FUWDailyRewardStatus& Status)
{
	SetLoading(false);

	if (!Result.bSuccess)
	{
		SetError(Result.ErrorMessage);
		return;
	}

	ClearError();
	RewardStatus = Status;
	CurrentStreak = Status.CurrentStreak;
	bAlreadyClaimed = Status.bClaimedToday;

	SetEmpty(false);
	OnRewardStatusLoaded.Broadcast(RewardStatus);
}

void UUWDailyRewardWidget::HandleRewardClaimed(const FUWApiResult& Result, const FUWDailyRewardInfo& ClaimedReward)
{
	SetLoading(false);

	if (Result.bSuccess)
	{
		// Update local state from the server response
		LastClaimedReward = ClaimedReward;
		CurrentStreak = ClaimedReward.Streak;
		bAlreadyClaimed = true;

		// Sum all reward amounts for the message
		int32 TotalRewardAmount = 0;
		for (const FUWPriceOption& Reward : ClaimedReward.Rewards)
		{
			TotalRewardAmount += Reward.Amount;
		}

		FString Message = FString::Printf(TEXT("Claimed %d credits! Streak: %d days."),
			TotalRewardAmount, ClaimedReward.Streak);
		OnRewardClaimed.Broadcast(true, Message);

		// Refresh balances so the UI reflects the new total
		UUWWorldsServiceClient* Client = GetServiceClient();
		if (Client)
		{
			Client->FetchBalances(
				UUWWorldsServiceClient::FOnBalancesFetched::CreateUObject(this, &UUWDailyRewardWidget::HandleBalancesFetched));
		}
	}
	else
	{
		OnRewardClaimed.Broadcast(false, Result.ErrorMessage);
	}
}

void UUWDailyRewardWidget::HandleBalancesFetched(const FUWApiResult& Result, const TArray<FUWCurrencyBalanceInfo>& InBalances)
{
	if (!Result.bSuccess)
	{
		UE_LOG(LogUWCommonUI, Warning, TEXT("UWDailyReward: Failed to fetch balances: %s"), *Result.ErrorMessage);
		return;
	}

	Balances = InBalances;
	OnBalancesUpdated.Broadcast(Balances);
}
