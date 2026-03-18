// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Leaderboard/UWLeaderboardTypes.h"
#include "UWLeaderboardSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWOnLeaderboardEntrySubmitted, FGameplayTag, Category, const FUWLeaderboardEntry&, Entry, int32, Rank);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnLeaderboardCleared, FGameplayTag, Category, const FString&, WorldId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnLeaderboardCategoryRegistered, const FUWLeaderboardCategory&, Category);

/**
 * Leaderboard subsystem — manages ranked scoreboards with local JSON persistence.
 *
 * Boards are identified by FGameplayTag (UW.Leaderboard.*).
 * Entries are kept sorted; rank queries are O(1) for top-N and
 * O(log N) for player lookup via binary search.
 *
 * Persistence: each category writes to
 *   {ProjectSavedDir}/Leaderboards/{CategoryTagName}[_{WorldId}].json
 *
 * Lifetime: UGameInstanceSubsystem — survives level transitions.
 */
UCLASS()
class UWGAMEPLAY_API UUWLeaderboardSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Category Registration ==========

	/** Register a new leaderboard category. Ignored if tag already registered. */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	void RegisterCategory(const FUWLeaderboardCategory& Category);

	/** Get all registered categories */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	TArray<FUWLeaderboardCategory> GetCategories() const;

	/** Check if a category is registered */
	UFUNCTION(BlueprintPure, Category = "UW|Leaderboard")
	bool IsCategoryRegistered(FGameplayTag CategoryTag) const;

	// ========== Entry Submission ==========

	/**
	 * Submit a score entry for a player.
	 * The entry is inserted in sorted order; the board is pruned to MaxEntries.
	 * Auto-saves the board to disk.
	 *
	 * @param CategoryTag  Which leaderboard to submit to
	 * @param Entry        The entry to submit
	 * @return             The 1-indexed rank assigned, or 0 if submission failed
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	int32 SubmitEntry(FGameplayTag CategoryTag, const FUWLeaderboardEntry& Entry);

	/**
	 * Convenience: submit by individual fields (no struct construction needed in BP).
	 * WorldId defaults to empty (global board).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard", meta = (AutoCreateRefTerm = "Metadata"))
	int32 SubmitScore(FGameplayTag CategoryTag, const FString& PlayerId, const FString& PlayerName,
		double Score, const TMap<FString, FString>& Metadata, const FString& WorldId = TEXT(""));

	// ========== Queries ==========

	/** Get the top N entries for a category (optionally filtered by time period and world). */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	TArray<FUWLeaderboardRankedEntry> GetTopEntries(FGameplayTag CategoryTag, int32 Count = 10,
		EUWLeaderboardTimePeriod TimePeriod = EUWLeaderboardTimePeriod::AllTime,
		const FString& WorldId = TEXT("")) const;

	/** Get the rank and entry for a specific player. Returns false if not found. */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	bool GetPlayerRank(FGameplayTag CategoryTag, const FString& PlayerId, FUWLeaderboardRankedEntry& OutResult,
		EUWLeaderboardTimePeriod TimePeriod = EUWLeaderboardTimePeriod::AllTime,
		const FString& WorldId = TEXT("")) const;

	/**
	 * Get entries around a specific player (context window).
	 * Returns up to CountAbove entries above the player's rank and CountBelow entries below,
	 * plus the player's own entry.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	TArray<FUWLeaderboardRankedEntry> GetEntriesAroundPlayer(FGameplayTag CategoryTag, const FString& PlayerId,
		int32 CountAbove = 2, int32 CountBelow = 2,
		EUWLeaderboardTimePeriod TimePeriod = EUWLeaderboardTimePeriod::AllTime,
		const FString& WorldId = TEXT("")) const;

	/** Get the total number of entries in a category (optionally filtered). */
	UFUNCTION(BlueprintPure, Category = "UW|Leaderboard")
	int32 GetEntryCount(FGameplayTag CategoryTag,
		EUWLeaderboardTimePeriod TimePeriod = EUWLeaderboardTimePeriod::AllTime,
		const FString& WorldId = TEXT("")) const;

	/** Get entries in a rank range [StartRank, EndRank] (1-indexed, inclusive). */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	TArray<FUWLeaderboardRankedEntry> GetEntriesInRange(FGameplayTag CategoryTag, int32 StartRank, int32 EndRank,
		EUWLeaderboardTimePeriod TimePeriod = EUWLeaderboardTimePeriod::AllTime,
		const FString& WorldId = TEXT("")) const;

	// ========== Management ==========

	/** Clear all entries for a category (optionally only for a specific world). Auto-saves. */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	void ClearLeaderboard(FGameplayTag CategoryTag, const FString& WorldId = TEXT(""));

	/** Remove a specific player's entries from a category. Auto-saves. */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	int32 RemovePlayerEntries(FGameplayTag CategoryTag, const FString& PlayerId, const FString& WorldId = TEXT(""));

	/** Force save all leaderboards to disk */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	void SaveAllLeaderboards();

	/** Force reload all leaderboards from disk */
	UFUNCTION(BlueprintCallable, Category = "UW|Leaderboard")
	void ReloadAllLeaderboards();

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Leaderboard|Events")
	FUWOnLeaderboardEntrySubmitted OnEntrySubmitted;

	UPROPERTY(BlueprintAssignable, Category = "UW|Leaderboard|Events")
	FUWOnLeaderboardCleared OnLeaderboardCleared;

	UPROPERTY(BlueprintAssignable, Category = "UW|Leaderboard|Events")
	FUWOnLeaderboardCategoryRegistered OnCategoryRegistered;

private:
	/** Board key = "TagName" or "TagName_WorldId" for per-world boards */
	struct FLeaderboardData
	{
		/** Sorted entries (best first — descending for HigherIsBetter, ascending otherwise) */
		TArray<FUWLeaderboardEntry> Entries;

		/** Whether data has been modified since last save */
		bool bDirty = false;
	};

	/** Category definitions keyed by tag */
	TMap<FGameplayTag, FUWLeaderboardCategory> Categories;

	/** Board data keyed by composite key (TagName or TagName_WorldId) */
	TMap<FString, FLeaderboardData> Boards;

	// --- Internal helpers ---

	/** Register default categories (Score, Kills, etc.) */
	void RegisterDefaultCategories();

	/** Build the map key for a board */
	FString MakeBoardKey(FGameplayTag CategoryTag, const FString& WorldId) const;

	/** Get or create board data for a key */
	FLeaderboardData& GetOrCreateBoard(const FString& Key);

	/** Get board data (const, returns nullptr if not found) */
	const FLeaderboardData* FindBoard(const FString& Key) const;

	/** Find the insertion index for a new entry (binary search, keeps sorted order) */
	int32 FindInsertionIndex(const TArray<FUWLeaderboardEntry>& Entries, double Score, bool bHigherIsBetter) const;

	/** Compute 1-indexed rank for an entry at a given array index (handles ties) */
	int32 ComputeRank(const TArray<FUWLeaderboardEntry>& Entries, int32 Index) const;

	/** Filter entries by time period, return indices into the original array */
	TArray<int32> FilterByTimePeriod(const TArray<FUWLeaderboardEntry>& Entries, EUWLeaderboardTimePeriod Period) const;

	/** Filter entries by world ID, return indices into the original array */
	TArray<int32> FilterByWorld(const TArray<FUWLeaderboardEntry>& Entries, const FString& WorldId) const;

	/** Combined filter: time + world. Returns indices into the original array. */
	TArray<int32> FilterEntries(const TArray<FUWLeaderboardEntry>& Entries,
		EUWLeaderboardTimePeriod Period, const FString& WorldId) const;

	/** Assign ranks to filtered entries (handles ties). Returns ranked entries with correct ranks. */
	TArray<FUWLeaderboardRankedEntry> AssignRanks(const TArray<FUWLeaderboardEntry>& AllEntries,
		const TArray<int32>& FilteredIndices, bool bHigherIsBetter) const;

	/** Get the cutoff timestamp for a time period */
	FDateTime GetTimePeriodCutoff(EUWLeaderboardTimePeriod Period) const;

	// --- Persistence ---

	/** Get the directory for leaderboard save files */
	FString GetSaveDirectory() const;

	/** Get the file path for a specific board key */
	FString GetSaveFilePath(const FString& BoardKey) const;

	/** Save a single board to JSON */
	void SaveBoard(const FString& BoardKey, const FLeaderboardData& Data);

	/** Load a single board from JSON */
	bool LoadBoard(const FString& BoardKey, FLeaderboardData& OutData);

	/** Load all boards for all registered categories */
	void LoadAllBoards();

	/** Serialize an entry to JSON */
	TSharedPtr<FJsonObject> EntryToJson(const FUWLeaderboardEntry& Entry) const;

	/** Deserialize an entry from JSON */
	bool JsonToEntry(const TSharedPtr<FJsonObject>& JsonObj, FUWLeaderboardEntry& OutEntry) const;
};
