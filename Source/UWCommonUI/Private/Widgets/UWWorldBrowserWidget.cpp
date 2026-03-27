// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWWorldBrowserWidget.h"
#include "Network/UWWorldsServiceClient.h"
#include "UWCommonUI.h"

UUWWorldBrowserWidget::UUWWorldBrowserWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// --- Activation ---

void UUWWorldBrowserWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	// Reset query and fetch the first page automatically
	CurrentQuery = FUWWorldQuery();
	CurrentQuery.Page = 1;
	CurrentQuery.PerPage = PageSize;
	bAppendResults = false;
	ExecuteQuery();
}

void UUWWorldBrowserWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
}

// --- Search / Filter / Sort ---

void UUWWorldBrowserWidget::Search(const FString& Text)
{
	CurrentQuery.SearchText = Text;
	CurrentQuery.Page = 1;
	bAppendResults = false;
	ExecuteQuery();
}

void UUWWorldBrowserWidget::SetGenreFilter(const FString& Genre)
{
	CurrentQuery.Genre = Genre;
	CurrentQuery.Page = 1;
	bAppendResults = false;
	ExecuteQuery();
}

void UUWWorldBrowserWidget::SetSortMode(const FString& SortBy)
{
	CurrentQuery.SortBy = SortBy;
	CurrentQuery.Page = 1;
	bAppendResults = false;
	ExecuteQuery();
}

void UUWWorldBrowserWidget::LoadNextPage()
{
	if (bIsLoading)
	{
		return;
	}

	// Check if there are more pages
	const int32 LoadedCount = CurrentWorlds.Num();
	if (LoadedCount >= TotalResults && TotalResults > 0)
	{
		return;
	}

	CurrentQuery.Page++;
	bAppendResults = true;
	ExecuteQuery();
}

void UUWWorldBrowserWidget::Refresh()
{
	CurrentQuery.Page = 1;
	bAppendResults = false;
	ExecuteQuery();
}

// --- Selection ---

void UUWWorldBrowserWidget::SelectWorld(const FUWWorldSummary& World)
{
	SelectedWorld = World;
	OnWorldSelected.Broadcast(World);
}

void UUWWorldBrowserWidget::ToggleFavorite(const FString& InWorldId)
{
	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		UE_LOG(LogUWCommonUI, Warning, TEXT("UWWorldBrowser: Service client unavailable for ToggleFavorite"));
		return;
	}

	TWeakObjectPtr<UUWWorldBrowserWidget> WeakThis(this);
	const FString CapturedWorldId = InWorldId;

	Client->ToggleFavorite(
		InWorldId,
		UUWWorldsServiceClient::FOnFavoriteToggled::CreateLambda(
			[WeakThis, CapturedWorldId](const FUWApiResult& Result, const FUWFavoriteResult& FavResult)
			{
				if (WeakThis.IsValid())
				{
					WeakThis->HandleFavoriteToggled(Result, CapturedWorldId, FavResult.bIsFavorited);
				}
			}));
}

// --- Internal ---

void UUWWorldBrowserWidget::ExecuteQuery()
{
	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		SetError(TEXT("Service unavailable. Please try again later."));
		return;
	}

	SetLoading(true);

	Client->FetchWorlds(
		CurrentQuery,
		UUWWorldsServiceClient::FOnWorldsFetched::CreateUObject(this, &UUWWorldBrowserWidget::HandleWorldsFetched));
}

void UUWWorldBrowserWidget::HandleWorldsFetched(const FUWApiResult& Result, const FUWPaginatedWorlds& Data)
{
	SetLoading(false);

	if (!Result.bSuccess)
	{
		SetError(Result.ErrorMessage);
		return;
	}

	ClearError();
	TotalResults = Data.Total;

	if (bAppendResults)
	{
		CurrentWorlds.Append(Data.Items);
	}
	else
	{
		CurrentWorlds = Data.Items;
	}

	const bool bHasMore = CurrentWorlds.Num() < TotalResults;

	SetEmpty(CurrentWorlds.Num() == 0);
	OnWorldsLoaded.Broadcast(CurrentWorlds);
	OnPaginationChanged.Broadcast(CurrentQuery.Page, bHasMore);
}

void UUWWorldBrowserWidget::HandleFavoriteToggled(const FUWApiResult& Result, const FString& WorldId, bool bNowFavorited)
{
	if (!Result.bSuccess)
	{
		UE_LOG(LogUWCommonUI, Warning, TEXT("UWWorldBrowser: Favorite toggle failed for %s: %s"),
			*WorldId, *Result.ErrorMessage);
		return;
	}

	OnFavoriteToggled.Broadcast(WorldId, bNowFavorited);
}
