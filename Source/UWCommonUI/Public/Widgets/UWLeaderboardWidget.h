// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Widgets/UWAsyncContentWidget.h"
#include "Core/UWWorldsTypes.h"
#include "UWLeaderboardWidget.generated.h"

/**
 * Leaderboard widget — displays ranked player entries for a specific world.
 * Supports multiple named leaderboards, time period filtering, and player rank lookup.
 *
 * Usage:
 *   1. Call SetWorldId before or during activation (e.g., from a level-detail screen).
 *   2. Widget fetches entries automatically on activation.
 *   3. Use SetPeriod to switch between "all_time", "weekly", "daily".
 *   4. Bind to OnEntriesLoaded to populate a list view in Blueprint.
 */
UCLASS(Abstract, Blueprintable)
class UWCOMMONUI_API UUWLeaderboardWidget : public UUWAsyncContentWidget
{
	GENERATED_BODY()

public:
	UUWLeaderboardWidget(const FObjectInitializer& ObjectInitializer);

	// --- Configuration ---

	/** Set the world whose leaderboard to display. Triggers a fetch if the widget is active. */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	void SetWorldId(const FString& InWorldId);

	/** Set the leaderboard name (e.g., "score", "time", "kills"). Default: "score". */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	void SetLeaderboardName(const FString& InName);

	/** Set the time period: "all_time", "weekly", or "daily". */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	void SetPeriod(const FString& InPeriod);

	/** Maximum entries to fetch. Default: 50. */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	void SetLimit(int32 InLimit);

	/** Re-fetch with current settings. */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	void Refresh();

	// --- Delegates ---

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnLeaderboardEntriesLoaded, const TArray<FUWLeaderboardEntryInfo>&, Entries);
	/** Fired when leaderboard entries arrive from the service. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Leaderboard")
	FOnLeaderboardEntriesLoaded OnEntriesLoaded;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPlayerRankLoaded, const FUWLeaderboardEntryInfo&, PlayerEntry);
	/** Fired when the local player's rank is found within the results. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Leaderboard")
	FOnPlayerRankLoaded OnPlayerRankLoaded;

protected:
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;

	/** Entries currently displayed. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboard")
	TArray<FUWLeaderboardEntryInfo> CurrentEntries;

	/** The world ID we are viewing. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboard")
	FString WorldId;

	/** Active leaderboard name. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboard")
	FString LeaderboardName = TEXT("score");

	/** Active time period. */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Leaderboard")
	FString Period = TEXT("all_time");

	/** Max entries. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|Leaderboard")
	int32 Limit = 50;

private:
	void ExecuteFetch();
	void HandleLeaderboardFetched(const FUWApiResult& Result, const FUWLeaderboardData& Data);
};
