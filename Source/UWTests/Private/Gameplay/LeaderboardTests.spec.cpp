// Copyright NALWorlds Team. All Rights Reserved.

#include "Misc/AutomationTest.h"
#include "GameplayTagsManager.h"
#include "Leaderboard/UWLeaderboardTypes.h"
#include "Leaderboard/UWLeaderboardTags.h"
#include "../Helpers/UWTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FUWLeaderboardSpec, "UEWorlds.Gameplay.Leaderboard",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

END_DEFINE_SPEC(FUWLeaderboardSpec)

void FUWLeaderboardSpec::Define()
{
	Describe(TEXT("FUWLeaderboardEntry"), [this]()
	{
		It(TEXT("should initialize with default values"), [this]()
		{
			FUWLeaderboardEntry Entry;

			TestEqual(TEXT("Default score is 0"), Entry.Score, 0.0);
			TestTrue(TEXT("Default player name is empty"), Entry.PlayerName.IsEmpty());
			TestTrue(TEXT("Default player ID is empty"), Entry.PlayerId.IsEmpty());
			TestTrue(TEXT("Timestamp is set"), Entry.Timestamp.GetTicks() > 0);
		});

		It(TEXT("should store player data correctly"), [this]()
		{
			FUWLeaderboardEntry Entry;
			Entry.PlayerName = TEXT("TestPlayer");
			Entry.PlayerId = TEXT("player_123");
			Entry.Score = 5000.0;
			Entry.WorldId = TEXT("world_abc");

			TestEqual(TEXT("Player name"), Entry.PlayerName, FString(TEXT("TestPlayer")));
			TestEqual(TEXT("Player ID"), Entry.PlayerId, FString(TEXT("player_123")));
			TestEqual(TEXT("Score"), Entry.Score, 5000.0);
			TestEqual(TEXT("World ID"), Entry.WorldId, FString(TEXT("world_abc")));
		});

		It(TEXT("should store arbitrary metadata"), [this]()
		{
			FUWLeaderboardEntry Entry;
			Entry.Metadata.Add(TEXT("GameMode"), TEXT("Deathmatch"));
			Entry.Metadata.Add(TEXT("Character"), TEXT("Warrior"));
			Entry.Metadata.Add(TEXT("Weapon"), TEXT("Sword"));

			TestEqual(TEXT("Metadata count"), Entry.Metadata.Num(), 3);
			TestEqual(TEXT("GameMode"), Entry.Metadata[TEXT("GameMode")], FString(TEXT("Deathmatch")));
			TestEqual(TEXT("Character"), Entry.Metadata[TEXT("Character")], FString(TEXT("Warrior")));
		});
	});

	Describe(TEXT("FUWLeaderboardCategory"), [this]()
	{
		It(TEXT("should default to higher-is-better"), [this]()
		{
			FUWLeaderboardCategory Category;
			TestTrue(TEXT("Default higher is better"), Category.bHigherIsBetter);
			TestEqual(TEXT("Default max entries 1000"), Category.MaxEntries, 1000);
			TestFalse(TEXT("Default not per-world"), Category.bPerWorld);
		});

		It(TEXT("should configure lowest-is-better for race times"), [this]()
		{
			FUWLeaderboardCategory RaceBoard;
			RaceBoard.DisplayName = FText::FromString(TEXT("Fastest Lap"));
			RaceBoard.bHigherIsBetter = false;
			RaceBoard.MaxEntries = 100;

			TestFalse(TEXT("Race: lower is better"), RaceBoard.bHigherIsBetter);
			TestEqual(TEXT("Max 100 entries"), RaceBoard.MaxEntries, 100);
		});

		It(TEXT("should configure per-world boards"), [this]()
		{
			FUWLeaderboardCategory WorldBoard;
			WorldBoard.bPerWorld = true;
			WorldBoard.MaxEntries = 500;

			TestTrue(TEXT("Per-world enabled"), WorldBoard.bPerWorld);
		});
	});

	Describe(TEXT("FUWLeaderboardRankedEntry"), [this]()
	{
		It(TEXT("should default to rank 0 (unranked)"), [this]()
		{
			FUWLeaderboardRankedEntry Ranked;
			TestEqual(TEXT("Default rank is 0"), Ranked.Rank, 0);
		});

		It(TEXT("should store rank with entry"), [this]()
		{
			FUWLeaderboardRankedEntry Ranked;
			Ranked.Rank = 1;
			Ranked.Entry.PlayerName = TEXT("TopPlayer");
			Ranked.Entry.Score = 99999.0;

			TestEqual(TEXT("Rank is 1"), Ranked.Rank, 1);
			TestEqual(TEXT("Player name"), Ranked.Entry.PlayerName, FString(TEXT("TopPlayer")));
			TestEqual(TEXT("Score"), Ranked.Entry.Score, 99999.0);
		});
	});

	Describe(TEXT("Ranking"), [this]()
	{
		It(TEXT("should sort entries correctly for higher-is-better"), [this]()
		{
			TArray<FUWLeaderboardEntry> Entries;

			FUWLeaderboardEntry E1;
			E1.PlayerName = TEXT("A");
			E1.Score = 500.0;
			Entries.Add(E1);

			FUWLeaderboardEntry E2;
			E2.PlayerName = TEXT("B");
			E2.Score = 1000.0;
			Entries.Add(E2);

			FUWLeaderboardEntry E3;
			E3.PlayerName = TEXT("C");
			E3.Score = 750.0;
			Entries.Add(E3);

			// Sort descending for higher-is-better
			Entries.Sort([](const FUWLeaderboardEntry& A, const FUWLeaderboardEntry& B)
			{
				return A.Score > B.Score;
			});

			TestEqual(TEXT("1st place is B (1000)"), Entries[0].PlayerName, FString(TEXT("B")));
			TestEqual(TEXT("2nd place is C (750)"), Entries[1].PlayerName, FString(TEXT("C")));
			TestEqual(TEXT("3rd place is A (500)"), Entries[2].PlayerName, FString(TEXT("A")));
		});

		It(TEXT("should sort entries correctly for lower-is-better"), [this]()
		{
			TArray<FUWLeaderboardEntry> Entries;

			FUWLeaderboardEntry E1;
			E1.PlayerName = TEXT("Slow");
			E1.Score = 120.5;
			Entries.Add(E1);

			FUWLeaderboardEntry E2;
			E2.PlayerName = TEXT("Fast");
			E2.Score = 45.2;
			Entries.Add(E2);

			FUWLeaderboardEntry E3;
			E3.PlayerName = TEXT("Medium");
			E3.Score = 80.0;
			Entries.Add(E3);

			// Sort ascending for lower-is-better
			Entries.Sort([](const FUWLeaderboardEntry& A, const FUWLeaderboardEntry& B)
			{
				return A.Score < B.Score;
			});

			TestEqual(TEXT("1st place is Fast (45.2)"), Entries[0].PlayerName, FString(TEXT("Fast")));
			TestEqual(TEXT("2nd place is Medium (80)"), Entries[1].PlayerName, FString(TEXT("Medium")));
			TestEqual(TEXT("3rd place is Slow (120.5)"), Entries[2].PlayerName, FString(TEXT("Slow")));
		});

		It(TEXT("should handle ties with shared rank"), [this]()
		{
			TArray<double> Scores = { 1000.0, 1000.0, 750.0, 500.0 };
			TArray<int32> Ranks;

			int32 CurrentRank = 1;
			for (int32 i = 0; i < Scores.Num(); ++i)
			{
				if (i > 0 && Scores[i] < Scores[i - 1])
				{
					CurrentRank = i + 1; // Skip ranks for ties
				}
				Ranks.Add(CurrentRank);
			}

			TestEqual(TEXT("First tied player is rank 1"), Ranks[0], 1);
			TestEqual(TEXT("Second tied player is rank 1"), Ranks[1], 1);
			TestEqual(TEXT("Third player is rank 3"), Ranks[2], 3);
			TestEqual(TEXT("Fourth player is rank 4"), Ranks[3], 4);
		});

		It(TEXT("should prune entries beyond max"), [this]()
		{
			int32 MaxEntries = 3;
			TArray<FUWLeaderboardEntry> Entries;

			for (int32 i = 0; i < 5; ++i)
			{
				FUWLeaderboardEntry Entry;
				Entry.Score = (double)(i * 100);
				Entries.Add(Entry);
			}

			// Sort descending
			Entries.Sort([](const FUWLeaderboardEntry& A, const FUWLeaderboardEntry& B)
			{
				return A.Score > B.Score;
			});

			// Prune
			if (Entries.Num() > MaxEntries)
			{
				Entries.SetNum(MaxEntries);
			}

			TestEqual(TEXT("Pruned to 3 entries"), Entries.Num(), 3);
			TestEqual(TEXT("Top entry score 400"), Entries[0].Score, 400.0);
		});
	});

	Describe(TEXT("TimePeriod"), [this]()
	{
		It(TEXT("should have all expected time periods"), [this]()
		{
			TestEqual(TEXT("AllTime is 0"), (uint8)EUWLeaderboardTimePeriod::AllTime, (uint8)0);
			TestEqual(TEXT("Daily is 1"), (uint8)EUWLeaderboardTimePeriod::Daily, (uint8)1);
			TestEqual(TEXT("Weekly is 2"), (uint8)EUWLeaderboardTimePeriod::Weekly, (uint8)2);
			TestEqual(TEXT("Seasonal is 3"), (uint8)EUWLeaderboardTimePeriod::Seasonal, (uint8)3);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
