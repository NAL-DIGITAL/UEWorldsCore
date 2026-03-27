// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/UWAsyncContentWidget.h"
#include "Core/UWWorldsTypes.h"
#include "UWRatingWidget.generated.h"

/**
 * Rating widget — lets players rate worlds (1-5 stars) with optional text reviews.
 * Also displays existing ratings from other players with pagination.
 *
 * Usage:
 *   1. Call SetWorldId to specify which world to rate / view ratings for.
 *   2. Widget fetches existing ratings on activation.
 *   3. Call SubmitRating for the player to leave a score + optional review.
 *   4. Bind to OnRatingsLoaded to populate a review list in Blueprint.
 */
UCLASS(Abstract, Blueprintable)
class UWCOMMONUI_API UUWRatingWidget : public UUWAsyncContentWidget
{
	GENERATED_BODY()

public:
	UUWRatingWidget(const FObjectInitializer& ObjectInitializer);

	// --- Configuration ---

	/** Set the world to rate / view. Triggers fetch if widget is active. */
	UFUNCTION(BlueprintCallable, Category = "UW|Rating")
	void SetWorldId(const FString& InWorldId);

	// --- Submitting ---

	/** Submit a rating (1-5) with an optional review text. */
	UFUNCTION(BlueprintCallable, Category = "UW|Rating")
	void SubmitRating(int32 Score, const FString& Review);

	// --- Browsing ---

	/** Load the next page of ratings. */
	UFUNCTION(BlueprintCallable, Category = "UW|Rating")
	void LoadNextPage();

	/** Re-fetch ratings from page 1. */
	UFUNCTION(BlueprintCallable, Category = "UW|Rating")
	void Refresh();

	// --- Delegates ---

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRatingSubmitResult, bool, bSuccess, const FString&, Message);
	/** Fired after a rating submission attempt. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Rating")
	FOnRatingSubmitResult OnRatingSubmitResult;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnRatingsLoaded, const TArray<FUWRatingInfo>&, Ratings);
	/** Fired when a page of ratings arrives from the service. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Rating")
	FOnRatingsLoaded OnRatingsLoaded;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRatingPaginationChanged, int32, CurrentPage, bool, bHasMore);
	/** Fired after fetch so Blueprint can control "Load More". */
	UPROPERTY(BlueprintAssignable, Category = "UW|Rating")
	FOnRatingPaginationChanged OnRatingPaginationChanged;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAverageRatingUpdated, float, AverageScore, int32, TotalRatings);
	/** Fired when the average score is known (from fetch metadata). */
	UPROPERTY(BlueprintAssignable, Category = "UW|Rating")
	FOnAverageRatingUpdated OnAverageRatingUpdated;

protected:
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;

	/** Ratings currently displayed. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Rating")
	TArray<FUWRatingInfo> CurrentRatings;

	/** World being rated. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Rating")
	FString WorldId;

	/** Running average score. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Rating")
	float AverageScore = 0.0f;

	/** Total number of ratings for this world. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Rating")
	int32 TotalRatingCount = 0;

	/** Ratings per page. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Rating")
	int32 PageSize = 20;

private:
	int32 CurrentPage = 1;
	bool bAppendResults = false;

	void ExecuteRatingsFetch();
	void HandleRatingsFetched(const FUWApiResult& Result, const FUWPaginatedRatings& PaginatedRatings);
	void HandleRatingSubmitted(const FUWApiResult& Result, const FUWRatingInfo& SubmittedRating);
};
