// Copyright NALWorlds Team. All Rights Reserved.

#include "Widgets/UWRatingWidget.h"
#include "Network/UWWorldsServiceClient.h"
#include "UWCommonUI.h"

UUWRatingWidget::UUWRatingWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// --- Activation ---

void UUWRatingWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	if (!WorldId.IsEmpty())
	{
		CurrentPage = 1;
		bAppendResults = false;
		ExecuteRatingsFetch();
	}
}

void UUWRatingWidget::NativeOnDeactivated()
{
	Super::NativeOnDeactivated();
}

// --- Configuration ---

void UUWRatingWidget::SetWorldId(const FString& InWorldId)
{
	WorldId = InWorldId;

	if (IsActivated() && !WorldId.IsEmpty())
	{
		CurrentPage = 1;
		bAppendResults = false;
		ExecuteRatingsFetch();
	}
}

// --- Submitting ---

void UUWRatingWidget::SubmitRating(int32 Score, const FString& Review)
{
	if (WorldId.IsEmpty())
	{
		OnRatingSubmitResult.Broadcast(false, TEXT("No world selected."));
		return;
	}

	// Clamp score to valid range
	Score = FMath::Clamp(Score, 1, 5);

	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		OnRatingSubmitResult.Broadcast(false, TEXT("Service unavailable."));
		return;
	}

	SetLoading(true);

	Client->SubmitRating(
		WorldId,
		Score,
		Review,
		UUWWorldsServiceClient::FOnRatingSubmitted::CreateUObject(this, &UUWRatingWidget::HandleRatingSubmitted));
}

// --- Browsing ---

void UUWRatingWidget::LoadNextPage()
{
	if (bIsLoading)
	{
		return;
	}

	if (CurrentRatings.Num() >= TotalRatingCount && TotalRatingCount > 0)
	{
		return;
	}

	CurrentPage++;
	bAppendResults = true;
	ExecuteRatingsFetch();
}

void UUWRatingWidget::Refresh()
{
	CurrentPage = 1;
	bAppendResults = false;
	ExecuteRatingsFetch();
}

// --- Internal ---

void UUWRatingWidget::ExecuteRatingsFetch()
{
	if (WorldId.IsEmpty())
	{
		SetEmpty(true);
		return;
	}

	UUWWorldsServiceClient* Client = GetServiceClient();
	if (!Client)
	{
		SetError(TEXT("Service unavailable. Please try again later."));
		return;
	}

	SetLoading(true);

	Client->FetchRatings(
		WorldId,
		CurrentPage,
		PageSize,
		UUWWorldsServiceClient::FOnRatingsFetched::CreateUObject(this, &UUWRatingWidget::HandleRatingsFetched));
}

void UUWRatingWidget::HandleRatingsFetched(const FUWApiResult& Result, const FUWPaginatedRatings& PaginatedRatings)
{
	SetLoading(false);

	if (!Result.bSuccess)
	{
		SetError(Result.ErrorMessage);
		return;
	}

	ClearError();
	TotalRatingCount = PaginatedRatings.Total;

	if (bAppendResults)
	{
		CurrentRatings.Append(PaginatedRatings.Items);
	}
	else
	{
		CurrentRatings = PaginatedRatings.Items;
	}

	const bool bHasMore = PaginatedRatings.Page < PaginatedRatings.Pages;

	SetEmpty(CurrentRatings.Num() == 0);
	OnRatingsLoaded.Broadcast(CurrentRatings);
	OnRatingPaginationChanged.Broadcast(CurrentPage, bHasMore);
}

void UUWRatingWidget::HandleRatingSubmitted(const FUWApiResult& Result, const FUWRatingInfo& SubmittedRating)
{
	SetLoading(false);

	if (Result.bSuccess)
	{
		FString Message = FString::Printf(TEXT("Rating submitted successfully (%d/5)."), SubmittedRating.Score);
		OnRatingSubmitResult.Broadcast(true, Message);

		// Refresh ratings to show the updated list and average
		CurrentPage = 1;
		bAppendResults = false;
		ExecuteRatingsFetch();
	}
	else
	{
		OnRatingSubmitResult.Broadcast(false, Result.ErrorMessage);
	}
}
