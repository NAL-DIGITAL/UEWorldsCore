// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/UWAsyncContentWidget.h"
#include "Core/UWWorldsTypes.h"
#include "UWWorldBrowserWidget.generated.h"

/**
 * Level browser — the main entry point for discovering and selecting worlds.
 * Supports text search, genre filtering, sort modes, pagination, and favorites.
 *
 * Usage:
 *   1. Widget auto-fetches the first page on activation.
 *   2. Use Search/SetGenreFilter/SetSortMode to refine results.
 *   3. Bind to OnWorldsLoaded in Blueprint to populate a list view.
 *   4. Call SelectWorld when the player picks one — OnWorldSelected fires.
 */
UCLASS(Abstract, Blueprintable)
class UWCOMMONUI_API UUWWorldBrowserWidget : public UUWAsyncContentWidget
{
	GENERATED_BODY()

public:
	UUWWorldBrowserWidget(const FObjectInitializer& ObjectInitializer);

	// --- Search / filter / sort ---

	/** Full-text search. Resets to page 1 and fetches. */
	UFUNCTION(BlueprintCallable, Category = "UW|LevelBrowser")
	void Search(const FString& Text);

	/** Filter by genre tag (e.g. "Survival", "Puzzle"). Empty string clears the filter. */
	UFUNCTION(BlueprintCallable, Category = "UW|LevelBrowser")
	void SetGenreFilter(const FString& Genre);

	/** Sort mode: "newest", "popular", "top_rated", "most_played". */
	UFUNCTION(BlueprintCallable, Category = "UW|LevelBrowser")
	void SetSortMode(const FString& SortBy);

	/** Fetch the next page (append results). No-op if already on the last page. */
	UFUNCTION(BlueprintCallable, Category = "UW|LevelBrowser")
	void LoadNextPage();

	/** Re-fetch the current query from page 1. */
	UFUNCTION(BlueprintCallable, Category = "UW|LevelBrowser")
	void Refresh();

	// --- Selection ---

	/** Mark a world as selected. Fires OnWorldSelected. */
	UFUNCTION(BlueprintCallable, Category = "UW|LevelBrowser")
	void SelectWorld(const FUWWorldSummary& World);

	/** Toggle favourite status for a world. Optimistically updates the local list. */
	UFUNCTION(BlueprintCallable, Category = "UW|LevelBrowser")
	void ToggleFavorite(const FString& WorldId);

	// --- Delegates (BP-bindable) ---

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWorldsLoaded, const TArray<FUWWorldSummary>&, Worlds);
	/** Fired when a page of worlds arrives from the service. */
	UPROPERTY(BlueprintAssignable, Category = "UW|LevelBrowser")
	FOnWorldsLoaded OnWorldsLoaded;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWorldSelected, const FUWWorldSummary&, World);
	/** Fired when the player selects a world from the list. */
	UPROPERTY(BlueprintAssignable, Category = "UW|LevelBrowser")
	FOnWorldSelected OnWorldSelected;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnPaginationChanged, int32, CurrentPage, bool, bHasMore);
	/** Fired after every fetch so Blueprint can show/hide "Load More". */
	UPROPERTY(BlueprintAssignable, Category = "UW|LevelBrowser")
	FOnPaginationChanged OnPaginationChanged;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnLevelFavoriteToggled, const FString&, WorldId, bool, bIsFavorited);
	/** Fired after the service confirms a favourite toggle. */
	UPROPERTY(BlueprintAssignable, Category = "UW|LevelBrowser")
	FOnLevelFavoriteToggled OnFavoriteToggled;

protected:
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;

	/** Current worlds displayed in the list (accumulated across pages if appending). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|LevelBrowser")
	TArray<FUWWorldSummary> CurrentWorlds;

	/** Total results reported by the service for the current query. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|LevelBrowser")
	int32 TotalResults = 0;

	/** Currently selected world (if any). */
	UPROPERTY(BlueprintReadOnly, Category = "UW|LevelBrowser")
	FUWWorldSummary SelectedWorld;

	/** Number of results per page. Editable in defaults. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|LevelBrowser")
	int32 PageSize = 20;

private:
	/** The query currently being executed or last executed. */
	FUWWorldQuery CurrentQuery;

	/** Whether the next fetch should append (LoadNextPage) or replace (Search/Refresh). */
	bool bAppendResults = false;

	/** Send CurrentQuery to the service client. */
	void ExecuteQuery();

	/** Callback from service client. */
	void HandleWorldsFetched(const FUWApiResult& Result, const FUWPaginatedWorlds& Data);

	/** Callback from favourite toggle. */
	void HandleFavoriteToggled(const FUWApiResult& Result, const FString& WorldId, bool bNowFavorited);
};
