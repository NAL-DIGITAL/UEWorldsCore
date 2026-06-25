// Copyright NALWorlds Team. All Rights Reserved.

#include "Leaderboard/UWLeaderboardSubsystem.h"
#include "Leaderboard/UWLeaderboardTags.h"
#include "UWGameplay.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWLeaderboardSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	RegisterDefaultCategories();
	LoadAllBoards();

	UE_LOG(LogUWGameplay, Log, TEXT("LeaderboardSubsystem initialized with %d categories"), Categories.Num());
}

void UUWLeaderboardSubsystem::Deinitialize()
{
	SaveAllLeaderboards();
	Super::Deinitialize();
}

// ============================================================================
// Category Registration
// ============================================================================

void UUWLeaderboardSubsystem::RegisterCategory(const FUWLeaderboardCategory& Category)
{
	if (!Category.Tag.IsValid())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("LeaderboardSubsystem: Cannot register category with invalid tag"));
		return;
	}

	if (Categories.Contains(Category.Tag))
	{
		return; // Already registered, silently ignore
	}

	Categories.Add(Category.Tag, Category);

	// Load any existing data for this category
	const FString BoardKey = MakeBoardKey(Category.Tag, TEXT(""));
	if (!Boards.Contains(BoardKey))
	{
		FLeaderboardData Data;
		if (LoadBoard(BoardKey, Data))
		{
			Boards.Add(BoardKey, MoveTemp(Data));
		}
	}

	OnCategoryRegistered.Broadcast(Category);
	UE_LOG(LogUWGameplay, Verbose, TEXT("LeaderboardSubsystem: Registered category '%s'"), *Category.Tag.ToString());
}

TArray<FUWLeaderboardCategory> UUWLeaderboardSubsystem::GetCategories() const
{
	TArray<FUWLeaderboardCategory> Result;
	Categories.GenerateValueArray(Result);
	return Result;
}

bool UUWLeaderboardSubsystem::IsCategoryRegistered(FGameplayTag CategoryTag) const
{
	return Categories.Contains(CategoryTag);
}

// ============================================================================
// Entry Submission
// ============================================================================

int32 UUWLeaderboardSubsystem::SubmitEntry(FGameplayTag CategoryTag, const FUWLeaderboardEntry& Entry)
{
	const FUWLeaderboardCategory* Category = Categories.Find(CategoryTag);
	if (!Category)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("LeaderboardSubsystem: Category '%s' not registered"), *CategoryTag.ToString());
		return 0;
	}

	if (Entry.PlayerId.IsEmpty())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("LeaderboardSubsystem: Cannot submit entry with empty PlayerId"));
		return 0;
	}

	// Determine the board key
	const FString WorldId = Category->bPerWorld ? Entry.WorldId : TEXT("");
	const FString BoardKey = MakeBoardKey(CategoryTag, WorldId);
	FLeaderboardData& Board = GetOrCreateBoard(BoardKey);

	// Remove any existing entry for this player to prevent duplicates.
	// Only keep the better score (or always update if the new score is better).
	for (int32 i = Board.Entries.Num() - 1; i >= 0; --i)
	{
		if (Board.Entries[i].PlayerId == Entry.PlayerId)
		{
			// If existing score is already better, skip this submission.
			// Even on a no-op we still broadcast so subscribers can show "no
			// improvement" feedback and rely on a consistent rank value.
			const bool bExistingIsBetter = Category->bHigherIsBetter
				? (Board.Entries[i].Score >= Entry.Score)
				: (Board.Entries[i].Score <= Entry.Score);

			if (bExistingIsBetter)
			{
				const int32 ExistingRank = ComputeRank(Board.Entries, i);
				OnEntrySubmitted.Broadcast(CategoryTag, Board.Entries[i], ExistingRank);
				return ExistingRank;
			}

			// New score is better — remove old entry so we can insert the new one
			Board.Entries.RemoveAt(i);
			break;
		}
	}

	// Find insertion index using binary search
	const int32 InsertIdx = FindInsertionIndex(Board.Entries, Entry.Score, Category->bHigherIsBetter);

	// Insert at sorted position
	Board.Entries.Insert(Entry, InsertIdx);
	Board.bDirty = true;

	// Prune to MaxEntries (remove from the end — the worst entries)
	while (Board.Entries.Num() > Category->MaxEntries)
	{
		Board.Entries.RemoveAt(Board.Entries.Num() - 1);
	}

	// Compute the rank at the insertion index (may have been pruned)
	int32 Rank = 0;
	if (InsertIdx < Board.Entries.Num())
	{
		Rank = ComputeRank(Board.Entries, InsertIdx);
	}

	// Auto-save
	SaveBoard(BoardKey, Board);
	Board.bDirty = false;

	// Broadcast event
	OnEntrySubmitted.Broadcast(CategoryTag, Entry, Rank);

	UE_LOG(LogUWGameplay, Verbose, TEXT("LeaderboardSubsystem: Submitted entry for '%s' in '%s' — rank %d (score: %.2f)"),
		*Entry.PlayerName, *CategoryTag.ToString(), Rank, Entry.Score);

	return Rank;
}

int32 UUWLeaderboardSubsystem::SubmitScore(FGameplayTag CategoryTag, const FString& PlayerId,
	const FString& PlayerName, double Score, const TMap<FString, FString>& Metadata, const FString& WorldId)
{
	FUWLeaderboardEntry Entry;
	Entry.PlayerId = PlayerId;
	Entry.PlayerName = PlayerName;
	Entry.Score = Score;
	Entry.Metadata = Metadata;
	Entry.WorldId = WorldId;
	Entry.Timestamp = FDateTime::Now();
	return SubmitEntry(CategoryTag, Entry);
}

// ============================================================================
// Queries
// ============================================================================

TArray<FUWLeaderboardRankedEntry> UUWLeaderboardSubsystem::GetTopEntries(FGameplayTag CategoryTag, int32 Count,
	EUWLeaderboardTimePeriod TimePeriod, const FString& WorldId) const
{
	const FUWLeaderboardCategory* Category = Categories.Find(CategoryTag);
	if (!Category)
	{
		return {};
	}

	const FString EffectiveWorldId = Category->bPerWorld ? WorldId : TEXT("");
	const FString BoardKey = MakeBoardKey(CategoryTag, EffectiveWorldId);
	const FLeaderboardData* Board = FindBoard(BoardKey);
	if (!Board || Board->Entries.Num() == 0)
	{
		return {};
	}

	// Filter entries
	const TArray<int32> FilteredIndices = FilterEntries(Board->Entries, TimePeriod, EffectiveWorldId);
	if (FilteredIndices.Num() == 0)
	{
		return {};
	}

	// Assign ranks to filtered results
	TArray<FUWLeaderboardRankedEntry> Ranked = AssignRanks(Board->Entries, FilteredIndices, Category->bHigherIsBetter);

	// Truncate to Count
	if (Ranked.Num() > Count)
	{
		Ranked.SetNum(Count);
	}

	return Ranked;
}

bool UUWLeaderboardSubsystem::GetPlayerRank(FGameplayTag CategoryTag, const FString& PlayerId,
	FUWLeaderboardRankedEntry& OutResult, EUWLeaderboardTimePeriod TimePeriod, const FString& WorldId) const
{
	const FUWLeaderboardCategory* Category = Categories.Find(CategoryTag);
	if (!Category)
	{
		return false;
	}

	const FString EffectiveWorldId = Category->bPerWorld ? WorldId : TEXT("");
	const FString BoardKey = MakeBoardKey(CategoryTag, EffectiveWorldId);
	const FLeaderboardData* Board = FindBoard(BoardKey);
	if (!Board || Board->Entries.Num() == 0)
	{
		return false;
	}

	// Filter entries
	const TArray<int32> FilteredIndices = FilterEntries(Board->Entries, TimePeriod, EffectiveWorldId);
	TArray<FUWLeaderboardRankedEntry> Ranked = AssignRanks(Board->Entries, FilteredIndices, Category->bHigherIsBetter);

	// Find the player
	for (const FUWLeaderboardRankedEntry& RankedEntry : Ranked)
	{
		if (RankedEntry.Entry.PlayerId == PlayerId)
		{
			OutResult = RankedEntry;
			return true;
		}
	}

	return false;
}

TArray<FUWLeaderboardRankedEntry> UUWLeaderboardSubsystem::GetEntriesAroundPlayer(FGameplayTag CategoryTag,
	const FString& PlayerId, int32 CountAbove, int32 CountBelow,
	EUWLeaderboardTimePeriod TimePeriod, const FString& WorldId) const
{
	const FUWLeaderboardCategory* Category = Categories.Find(CategoryTag);
	if (!Category)
	{
		return {};
	}

	const FString EffectiveWorldId = Category->bPerWorld ? WorldId : TEXT("");
	const FString BoardKey = MakeBoardKey(CategoryTag, EffectiveWorldId);
	const FLeaderboardData* Board = FindBoard(BoardKey);
	if (!Board || Board->Entries.Num() == 0)
	{
		return {};
	}

	// Filter and rank
	const TArray<int32> FilteredIndices = FilterEntries(Board->Entries, TimePeriod, EffectiveWorldId);
	TArray<FUWLeaderboardRankedEntry> Ranked = AssignRanks(Board->Entries, FilteredIndices, Category->bHigherIsBetter);

	// Find player index in the ranked array
	int32 PlayerIndex = INDEX_NONE;
	for (int32 i = 0; i < Ranked.Num(); i++)
	{
		if (Ranked[i].Entry.PlayerId == PlayerId)
		{
			PlayerIndex = i;
			break;
		}
	}

	if (PlayerIndex == INDEX_NONE)
	{
		return {};
	}

	// Build the window [StartIdx, EndIdx]
	const int32 StartIdx = FMath::Max(0, PlayerIndex - CountAbove);
	const int32 EndIdx = FMath::Min(Ranked.Num() - 1, PlayerIndex + CountBelow);

	TArray<FUWLeaderboardRankedEntry> Result;
	Result.Reserve(EndIdx - StartIdx + 1);
	for (int32 i = StartIdx; i <= EndIdx; i++)
	{
		Result.Add(Ranked[i]);
	}

	return Result;
}

int32 UUWLeaderboardSubsystem::GetEntryCount(FGameplayTag CategoryTag,
	EUWLeaderboardTimePeriod TimePeriod, const FString& WorldId) const
{
	const FUWLeaderboardCategory* Category = Categories.Find(CategoryTag);
	if (!Category)
	{
		return 0;
	}

	const FString EffectiveWorldId = Category->bPerWorld ? WorldId : TEXT("");
	const FString BoardKey = MakeBoardKey(CategoryTag, EffectiveWorldId);
	const FLeaderboardData* Board = FindBoard(BoardKey);
	if (!Board)
	{
		return 0;
	}

	if (TimePeriod == EUWLeaderboardTimePeriod::AllTime && EffectiveWorldId.IsEmpty())
	{
		return Board->Entries.Num();
	}

	return FilterEntries(Board->Entries, TimePeriod, EffectiveWorldId).Num();
}

TArray<FUWLeaderboardRankedEntry> UUWLeaderboardSubsystem::GetEntriesInRange(FGameplayTag CategoryTag,
	int32 StartRank, int32 EndRank, EUWLeaderboardTimePeriod TimePeriod, const FString& WorldId) const
{
	if (StartRank < 1 || EndRank < StartRank)
	{
		return {};
	}

	const FUWLeaderboardCategory* Category = Categories.Find(CategoryTag);
	if (!Category)
	{
		return {};
	}

	const FString EffectiveWorldId = Category->bPerWorld ? WorldId : TEXT("");
	const FString BoardKey = MakeBoardKey(CategoryTag, EffectiveWorldId);
	const FLeaderboardData* Board = FindBoard(BoardKey);
	if (!Board || Board->Entries.Num() == 0)
	{
		return {};
	}

	// Filter and rank
	const TArray<int32> FilteredIndices = FilterEntries(Board->Entries, TimePeriod, EffectiveWorldId);
	TArray<FUWLeaderboardRankedEntry> Ranked = AssignRanks(Board->Entries, FilteredIndices, Category->bHigherIsBetter);

	// Extract the requested range (1-indexed to 0-indexed)
	TArray<FUWLeaderboardRankedEntry> Result;
	for (const FUWLeaderboardRankedEntry& RankedEntry : Ranked)
	{
		if (RankedEntry.Rank >= StartRank && RankedEntry.Rank <= EndRank)
		{
			Result.Add(RankedEntry);
		}
	}

	return Result;
}

// ============================================================================
// Management
// ============================================================================

void UUWLeaderboardSubsystem::ClearLeaderboard(FGameplayTag CategoryTag, const FString& WorldId)
{
	const FUWLeaderboardCategory* Category = Categories.Find(CategoryTag);
	if (!Category)
	{
		return;
	}

	const FString EffectiveWorldId = Category->bPerWorld ? WorldId : TEXT("");
	const FString BoardKey = MakeBoardKey(CategoryTag, EffectiveWorldId);
	FLeaderboardData& Board = GetOrCreateBoard(BoardKey);

	if (!EffectiveWorldId.IsEmpty() && Category->bPerWorld)
	{
		// Remove only entries for this world
		Board.Entries.RemoveAll([&EffectiveWorldId](const FUWLeaderboardEntry& Entry)
		{
			return Entry.WorldId == EffectiveWorldId;
		});
	}
	else
	{
		Board.Entries.Empty();
	}

	Board.bDirty = true;
	SaveBoard(BoardKey, Board);
	Board.bDirty = false;

	OnLeaderboardCleared.Broadcast(CategoryTag, EffectiveWorldId);
	UE_LOG(LogUWGameplay, Log, TEXT("LeaderboardSubsystem: Cleared board '%s'"), *BoardKey);
}

int32 UUWLeaderboardSubsystem::RemovePlayerEntries(FGameplayTag CategoryTag, const FString& PlayerId, const FString& WorldId)
{
	const FUWLeaderboardCategory* Category = Categories.Find(CategoryTag);
	if (!Category)
	{
		return 0;
	}

	const FString EffectiveWorldId = Category->bPerWorld ? WorldId : TEXT("");
	const FString BoardKey = MakeBoardKey(CategoryTag, EffectiveWorldId);
	FLeaderboardData* Board = Boards.Find(BoardKey);
	if (!Board)
	{
		return 0;
	}

	const int32 CountBefore = Board->Entries.Num();
	Board->Entries.RemoveAll([&PlayerId](const FUWLeaderboardEntry& Entry)
	{
		return Entry.PlayerId == PlayerId;
	});

	const int32 Removed = CountBefore - Board->Entries.Num();
	if (Removed > 0)
	{
		Board->bDirty = true;
		SaveBoard(BoardKey, *Board);
		Board->bDirty = false;
	}

	return Removed;
}

void UUWLeaderboardSubsystem::SaveAllLeaderboards()
{
	for (auto& Pair : Boards)
	{
		if (Pair.Value.bDirty)
		{
			SaveBoard(Pair.Key, Pair.Value);
			Pair.Value.bDirty = false;
		}
	}
}

void UUWLeaderboardSubsystem::ReloadAllLeaderboards()
{
	Boards.Empty();
	LoadAllBoards();
}

// ============================================================================
// Default Categories
// ============================================================================

void UUWLeaderboardSubsystem::RegisterDefaultCategories()
{
	auto MakeCategory = [](FGameplayTag Tag, const FText& Name, bool bHigherIsBetter, int32 MaxEntries = 1000, bool bPerWorld = false)
	{
		FUWLeaderboardCategory Cat;
		Cat.Tag = Tag;
		Cat.DisplayName = Name;
		Cat.bHigherIsBetter = bHigherIsBetter;
		Cat.MaxEntries = MaxEntries;
		Cat.bPerWorld = bPerWorld;
		return Cat;
	};

	RegisterCategory(MakeCategory(UWTags::Leaderboard_Score,          NSLOCTEXT("Leaderboard", "Score", "Score"),             true));
	RegisterCategory(MakeCategory(UWTags::Leaderboard_Kills,          NSLOCTEXT("Leaderboard", "Kills", "Kills"),             true));
	RegisterCategory(MakeCategory(UWTags::Leaderboard_Deaths,         NSLOCTEXT("Leaderboard", "Deaths", "Deaths"),           false)); // fewer deaths = better
	RegisterCategory(MakeCategory(UWTags::Leaderboard_KDRatio,        NSLOCTEXT("Leaderboard", "KDRatio", "K/D Ratio"),       true));
	RegisterCategory(MakeCategory(UWTags::Leaderboard_WavesCompleted, NSLOCTEXT("Leaderboard", "Waves", "Waves Completed"),   true, 1000, true));
	RegisterCategory(MakeCategory(UWTags::Leaderboard_FastestTime,    NSLOCTEXT("Leaderboard", "Fastest", "Fastest Time"),     false, 1000, true)); // lower time = better
	RegisterCategory(MakeCategory(UWTags::Leaderboard_HighScore,      NSLOCTEXT("Leaderboard", "HighScore", "High Score"),    true, 1000, true));
	RegisterCategory(MakeCategory(UWTags::Leaderboard_WinStreak,      NSLOCTEXT("Leaderboard", "WinStreak", "Win Streak"),    true));
}

// ============================================================================
// Internal Helpers
// ============================================================================

FString UUWLeaderboardSubsystem::MakeBoardKey(FGameplayTag CategoryTag, const FString& WorldId) const
{
	FString TagName = CategoryTag.ToString();
	// Replace dots with underscores for filesystem safety
	TagName.ReplaceCharInline(TEXT('.'), TEXT('_'));

	if (WorldId.IsEmpty())
	{
		return TagName;
	}

	// Sanitize WorldId for filesystem
	FString SafeWorldId = WorldId;
	SafeWorldId.ReplaceCharInline(TEXT('/'), TEXT('_'));
	SafeWorldId.ReplaceCharInline(TEXT('\\'), TEXT('_'));
	SafeWorldId.ReplaceCharInline(TEXT(':'), TEXT('_'));

	return FString::Printf(TEXT("%s_%s"), *TagName, *SafeWorldId);
}

UUWLeaderboardSubsystem::FLeaderboardData& UUWLeaderboardSubsystem::GetOrCreateBoard(const FString& Key)
{
	FLeaderboardData* Existing = Boards.Find(Key);
	if (Existing)
	{
		return *Existing;
	}

	FLeaderboardData NewBoard;
	Boards.Add(Key, MoveTemp(NewBoard));
	return Boards[Key];
}

const UUWLeaderboardSubsystem::FLeaderboardData* UUWLeaderboardSubsystem::FindBoard(const FString& Key) const
{
	return Boards.Find(Key);
}

int32 UUWLeaderboardSubsystem::FindInsertionIndex(const TArray<FUWLeaderboardEntry>& Entries, double Score, bool bHigherIsBetter) const
{
	// Binary search for the correct insertion point to maintain sorted order.
	// For bHigherIsBetter=true: descending order (highest first)
	// For bHigherIsBetter=false: ascending order (lowest first)
	int32 Low = 0;
	int32 High = Entries.Num();

	while (Low < High)
	{
		const int32 Mid = Low + (High - Low) / 2;
		const double MidScore = Entries[Mid].Score;

		bool bInsertBefore;
		if (bHigherIsBetter)
		{
			// Descending: new entry goes before entries with lower or equal scores
			bInsertBefore = (Score >= MidScore);
		}
		else
		{
			// Ascending: new entry goes before entries with higher or equal scores
			bInsertBefore = (Score <= MidScore);
		}

		if (bInsertBefore)
		{
			High = Mid;
		}
		else
		{
			Low = Mid + 1;
		}
	}

	return Low;
}

int32 UUWLeaderboardSubsystem::ComputeRank(const TArray<FUWLeaderboardEntry>& Entries, int32 Index) const
{
	if (Index < 0 || Index >= Entries.Num())
	{
		return 0;
	}

	// Walk backwards from Index to find the first entry with the same score.
	// All entries with the same score share the rank of the first occurrence.
	const double TargetScore = Entries[Index].Score;
	int32 Rank = Index + 1; // 1-indexed default

	for (int32 i = Index - 1; i >= 0; i--)
	{
		if (FMath::IsNearlyEqual(Entries[i].Score, TargetScore, UE_DOUBLE_SMALL_NUMBER))
		{
			Rank = i + 1; // Move rank up to the first tied entry
		}
		else
		{
			break;
		}
	}

	return Rank;
}

TArray<int32> UUWLeaderboardSubsystem::FilterByTimePeriod(const TArray<FUWLeaderboardEntry>& Entries,
	EUWLeaderboardTimePeriod Period) const
{
	TArray<int32> Result;

	if (Period == EUWLeaderboardTimePeriod::AllTime)
	{
		Result.Reserve(Entries.Num());
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			Result.Add(i);
		}
		return Result;
	}

	const FDateTime Cutoff = GetTimePeriodCutoff(Period);
	Result.Reserve(Entries.Num());
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		if (Entries[i].Timestamp >= Cutoff)
		{
			Result.Add(i);
		}
	}

	return Result;
}

TArray<int32> UUWLeaderboardSubsystem::FilterByWorld(const TArray<FUWLeaderboardEntry>& Entries,
	const FString& WorldId) const
{
	TArray<int32> Result;

	if (WorldId.IsEmpty())
	{
		Result.Reserve(Entries.Num());
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			Result.Add(i);
		}
		return Result;
	}

	Result.Reserve(Entries.Num());
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		if (Entries[i].WorldId == WorldId)
		{
			Result.Add(i);
		}
	}

	return Result;
}

TArray<int32> UUWLeaderboardSubsystem::FilterEntries(const TArray<FUWLeaderboardEntry>& Entries,
	EUWLeaderboardTimePeriod Period, const FString& WorldId) const
{
	// Fast path: no filtering needed
	if (Period == EUWLeaderboardTimePeriod::AllTime && WorldId.IsEmpty())
	{
		TArray<int32> Result;
		Result.Reserve(Entries.Num());
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			Result.Add(i);
		}
		return Result;
	}

	const FDateTime Cutoff = GetTimePeriodCutoff(Period);
	const bool bFilterTime = (Period != EUWLeaderboardTimePeriod::AllTime);
	const bool bFilterWorld = !WorldId.IsEmpty();

	TArray<int32> Result;
	Result.Reserve(Entries.Num());
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		if (bFilterTime && Entries[i].Timestamp < Cutoff)
		{
			continue;
		}
		if (bFilterWorld && Entries[i].WorldId != WorldId)
		{
			continue;
		}
		Result.Add(i);
	}

	return Result;
}

TArray<FUWLeaderboardRankedEntry> UUWLeaderboardSubsystem::AssignRanks(
	const TArray<FUWLeaderboardEntry>& AllEntries,
	const TArray<int32>& FilteredIndices,
	bool bHigherIsBetter) const
{
	TArray<FUWLeaderboardRankedEntry> Result;
	if (FilteredIndices.Num() == 0)
	{
		return Result;
	}

	// The filtered indices reference entries that are already in sorted order in AllEntries.
	// Since AllEntries is sorted by score, the filtered subset preserves that ordering.
	// We assign ranks sequentially, with ties getting the same rank.
	Result.Reserve(FilteredIndices.Num());

	int32 CurrentRank = 1;

	for (int32 i = 0; i < FilteredIndices.Num(); i++)
	{
		FUWLeaderboardRankedEntry RankedEntry;
		RankedEntry.Entry = AllEntries[FilteredIndices[i]];

		if (i > 0)
		{
			const double PrevScore = AllEntries[FilteredIndices[i - 1]].Score;
			const double CurScore = RankedEntry.Entry.Score;

			if (!FMath::IsNearlyEqual(PrevScore, CurScore, UE_DOUBLE_SMALL_NUMBER))
			{
				// Different score — rank is position+1
				CurrentRank = i + 1;
			}
			// Same score — keep previous rank (tie)
		}

		RankedEntry.Rank = CurrentRank;
		Result.Add(MoveTemp(RankedEntry));
	}

	return Result;
}

FDateTime UUWLeaderboardSubsystem::GetTimePeriodCutoff(EUWLeaderboardTimePeriod Period) const
{
	const FDateTime Now = FDateTime::Now();

	switch (Period)
	{
	case EUWLeaderboardTimePeriod::Daily:
		return Now - FTimespan::FromDays(1);
	case EUWLeaderboardTimePeriod::Weekly:
		return Now - FTimespan::FromDays(7);
	case EUWLeaderboardTimePeriod::Seasonal:
		return Now - FTimespan::FromDays(90);
	case EUWLeaderboardTimePeriod::AllTime:
	default:
		return FDateTime::MinValue();
	}
}

// ============================================================================
// Persistence
// ============================================================================

FString UUWLeaderboardSubsystem::GetSaveDirectory() const
{
	return FPaths::ProjectSavedDir() / TEXT("Leaderboards");
}

FString UUWLeaderboardSubsystem::GetSaveFilePath(const FString& BoardKey) const
{
	return GetSaveDirectory() / FString::Printf(TEXT("%s.json"), *BoardKey);
}

void UUWLeaderboardSubsystem::SaveBoard(const FString& BoardKey, const FLeaderboardData& Data)
{
	const FString FilePath = GetSaveFilePath(BoardKey);

	// Ensure directory exists
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.CreateDirectoryTree(*GetSaveDirectory());

	// Build JSON array
	TArray<TSharedPtr<FJsonValue>> JsonEntries;
	JsonEntries.Reserve(Data.Entries.Num());
	for (const FUWLeaderboardEntry& Entry : Data.Entries)
	{
		TSharedPtr<FJsonObject> JsonEntry = EntryToJson(Entry);
		if (JsonEntry.IsValid())
		{
			JsonEntries.Add(MakeShared<FJsonValueObject>(JsonEntry));
		}
	}

	// Root object
	TSharedPtr<FJsonObject> RootObj = MakeShared<FJsonObject>();
	RootObj->SetStringField(TEXT("boardKey"), BoardKey);
	RootObj->SetNumberField(TEXT("version"), 1);
	RootObj->SetStringField(TEXT("savedAt"), FDateTime::Now().ToIso8601());
	RootObj->SetArrayField(TEXT("entries"), JsonEntries);

	// Serialize to string
	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	if (FJsonSerializer::Serialize(RootObj.ToSharedRef(), Writer))
	{
		if (FFileHelper::SaveStringToFile(OutputString, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
		{
			UE_LOG(LogUWGameplay, Verbose, TEXT("LeaderboardSubsystem: Saved board '%s' (%d entries) to %s"),
				*BoardKey, Data.Entries.Num(), *FilePath);
		}
		else
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("LeaderboardSubsystem: Failed to write file '%s'"), *FilePath);
		}
	}
}

bool UUWLeaderboardSubsystem::LoadBoard(const FString& BoardKey, FLeaderboardData& OutData)
{
	const FString FilePath = GetSaveFilePath(BoardKey);

	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *FilePath))
	{
		// File doesn't exist yet — not an error
		return false;
	}

	TSharedPtr<FJsonObject> RootObj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
	if (!FJsonSerializer::Deserialize(Reader, RootObj) || !RootObj.IsValid())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("LeaderboardSubsystem: Failed to parse JSON from '%s'"), *FilePath);
		return false;
	}

	const TArray<TSharedPtr<FJsonValue>>* EntriesArray = nullptr;
	if (!RootObj->TryGetArrayField(TEXT("entries"), EntriesArray) || !EntriesArray)
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("LeaderboardSubsystem: No 'entries' array in '%s'"), *FilePath);
		return false;
	}

	OutData.Entries.Empty();
	OutData.Entries.Reserve(EntriesArray->Num());

	for (const TSharedPtr<FJsonValue>& JsonVal : *EntriesArray)
	{
		const TSharedPtr<FJsonObject>* EntryObj = nullptr;
		if (JsonVal.IsValid() && JsonVal->TryGetObject(EntryObj) && EntryObj && EntryObj->IsValid())
		{
			FUWLeaderboardEntry Entry;
			if (JsonToEntry(*EntryObj, Entry))
			{
				OutData.Entries.Add(MoveTemp(Entry));
			}
		}
	}

	OutData.bDirty = false;

	UE_LOG(LogUWGameplay, Log, TEXT("LeaderboardSubsystem: Loaded board '%s' with %d entries from %s"),
		*BoardKey, OutData.Entries.Num(), *FilePath);

	return true;
}

void UUWLeaderboardSubsystem::LoadAllBoards()
{
	const FString SaveDir = GetSaveDirectory();
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();

	if (!PlatformFile.DirectoryExists(*SaveDir))
	{
		return; // No save directory yet — first run
	}

	// Iterate all .json files in the save directory
	TArray<FString> FoundFiles;
	PlatformFile.FindFiles(FoundFiles, *SaveDir, TEXT(".json"));

	for (const FString& FilePath : FoundFiles)
	{
		const FString FileName = FPaths::GetBaseFilename(FilePath);
		FLeaderboardData Data;
		if (LoadBoard(FileName, Data))
		{
			Boards.Add(FileName, MoveTemp(Data));
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("LeaderboardSubsystem: Loaded %d boards from disk"), Boards.Num());
}

TSharedPtr<FJsonObject> UUWLeaderboardSubsystem::EntryToJson(const FUWLeaderboardEntry& Entry) const
{
	TSharedPtr<FJsonObject> Obj = MakeShared<FJsonObject>();

	Obj->SetStringField(TEXT("playerName"), Entry.PlayerName);
	Obj->SetStringField(TEXT("playerId"), Entry.PlayerId);
	Obj->SetNumberField(TEXT("score"), Entry.Score);
	Obj->SetStringField(TEXT("timestamp"), Entry.Timestamp.ToIso8601());
	Obj->SetStringField(TEXT("worldId"), Entry.WorldId);

	// Metadata as sub-object
	if (Entry.Metadata.Num() > 0)
	{
		TSharedPtr<FJsonObject> MetaObj = MakeShared<FJsonObject>();
		for (const auto& Pair : Entry.Metadata)
		{
			MetaObj->SetStringField(Pair.Key, Pair.Value);
		}
		Obj->SetObjectField(TEXT("metadata"), MetaObj);
	}

	return Obj;
}

bool UUWLeaderboardSubsystem::JsonToEntry(const TSharedPtr<FJsonObject>& JsonObj, FUWLeaderboardEntry& OutEntry) const
{
	if (!JsonObj.IsValid())
	{
		return false;
	}

	if (!JsonObj->TryGetStringField(TEXT("playerId"), OutEntry.PlayerId) || OutEntry.PlayerId.IsEmpty())
	{
		return false;
	}

	JsonObj->TryGetStringField(TEXT("playerName"), OutEntry.PlayerName);
	OutEntry.Score = JsonObj->GetNumberField(TEXT("score"));
	OutEntry.WorldId = JsonObj->GetStringField(TEXT("worldId"));

	// Parse timestamp
	FString TimestampStr;
	if (JsonObj->TryGetStringField(TEXT("timestamp"), TimestampStr))
	{
		FDateTime::ParseIso8601(*TimestampStr, OutEntry.Timestamp);
	}

	// Parse metadata
	const TSharedPtr<FJsonObject>* MetaObj = nullptr;
	if (JsonObj->TryGetObjectField(TEXT("metadata"), MetaObj) && MetaObj && MetaObj->IsValid())
	{
		for (const auto& Pair : (*MetaObj)->Values)
		{
			FString Value;
			if (Pair.Value.IsValid() && Pair.Value->TryGetString(Value))
			{
				OutEntry.Metadata.Add(FString(*Pair.Key), Value);
			}
		}
	}

	return true;
}
