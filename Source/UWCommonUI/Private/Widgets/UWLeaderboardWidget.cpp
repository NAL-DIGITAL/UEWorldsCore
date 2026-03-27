// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWLeaderboardWidget.h"
#include "Network/UWWorldsServiceClient.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "UWCommonUI.h"

UUWLeaderboardWidget::UUWLeaderboardWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// --- Activation ---

void UUWLeaderboardWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	if (!WorldId.IsEmpty())
	{
		ExecuteFetch();
	}
}

void UUWLeaderboardWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
}

// --- Configuration ---

void UUWLeaderboardWidget::SetWorldId(const FString& InWorldId)
{
	WorldId = InWorldId;

	// If the widget is already active, fetch immediately
	if (IsActivated() && !WorldId.IsEmpty())
	{
		ExecuteFetch();
	}
}

void UUWLeaderboardWidget::SetLeaderboardName(const FString& InName)
{
	LeaderboardName = InName.IsEmpty() ? TEXT("score") : InName;

	if (IsActivated() && !WorldId.IsEmpty())
	{
		ExecuteFetch();
	}
}

void UUWLeaderboardWidget::SetPeriod(const FString& InPeriod)
{
	Period = InPeriod.IsEmpty() ? TEXT("all_time") : InPeriod;

	if (IsActivated() && !WorldId.IsEmpty())
	{
		ExecuteFetch();
	}
}

void UUWLeaderboardWidget::SetLimit(int32 InLimit)
{
	Limit = FMath::Clamp(InLimit, 1, 500);
}

void UUWLeaderboardWidget::Refresh()
{
	if (!WorldId.IsEmpty())
	{
		ExecuteFetch();
	}
}

// --- Internal ---

void UUWLeaderboardWidget::ExecuteFetch()
{
	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		SetError(TEXT("Service unavailable. Please try again later."));
		return;
	}

	SetLoading(true);

	Client->FetchLeaderboard(
		WorldId,
		LeaderboardName,
		Period,
		Limit,
		UUWWorldsServiceClient::FOnLeaderboardFetched::CreateUObject(this, &UUWLeaderboardWidget::HandleLeaderboardFetched));
}

void UUWLeaderboardWidget::HandleLeaderboardFetched(const FUWApiResult& Result, const FUWLeaderboardData& Data)
{
	SetLoading(false);

	if (!Result.bSuccess)
	{
		SetError(Result.ErrorMessage);
		return;
	}

	ClearError();
	CurrentEntries = Data.Entries;

	SetEmpty(CurrentEntries.Num() == 0);
	OnEntriesLoaded.Broadcast(CurrentEntries);

	// Attempt to find the local player's entry and broadcast it
	FString LocalPlayerName;
	if (const APlayerController* PC = GetOwningPlayer())
	{
		if (const APlayerState* PS = PC->GetPlayerState<APlayerState>())
		{
			LocalPlayerName = PS->GetPlayerName();
		}
	}

	if (!LocalPlayerName.IsEmpty())
	{
		for (const FUWLeaderboardEntryInfo& Entry : CurrentEntries)
		{
			if (Entry.PlayerName.Equals(LocalPlayerName, ESearchCase::IgnoreCase))
			{
				OnPlayerRankLoaded.Broadcast(Entry);
				break;
			}
		}
	}
}
