// Copyright NALWorlds Team. All Rights Reserved.

#include "Playlist/UWMinigamePlaylistSubsystem.h"
#include "UWGameplay.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"

// ============================================================================
// Lifecycle
// ============================================================================

void UUWMinigamePlaylistSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogUWGameplay, Log, TEXT("MinigamePlaylistSubsystem initialized."));
}

void UUWMinigamePlaylistSubsystem::Deinitialize()
{
	ClearPhaseTimer();
	Super::Deinitialize();
}

// ============================================================================
// Playlist Control
// ============================================================================

bool UUWMinigamePlaylistSubsystem::StartPlaylist(const FUWPlaylistConfig& InConfig)
{
	if (State != EUWPlaylistState::None && State != EUWPlaylistState::Finished)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("MinigamePlaylistSubsystem::StartPlaylist - Cannot start, already in state %d."),
			static_cast<int32>(State));
		return false;
	}

	if (InConfig.Games.Num() == 0)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("MinigamePlaylistSubsystem::StartPlaylist - Config has no games."));
		return false;
	}

	// Store config
	Config = InConfig;

	// Optionally randomize game order
	if (Config.bRandomizeOrder)
	{
		const int32 NumGames = Config.Games.Num();
		for (int32 i = NumGames - 1; i > 0; --i)
		{
			const int32 j = FMath::RandRange(0, i);
			if (i != j)
			{
				Config.Games.Swap(i, j);
			}
		}
		UE_LOG(LogUWGameplay, Log, TEXT("MinigamePlaylistSubsystem: Randomized game order (%d games)."), NumGames);
	}

	// Reset state
	CurrentGameIndex = -1;
	PlayerScores.Empty();

	// Gather players from the world
	GatherCurrentPlayers();

	UE_LOG(LogUWGameplay, Log,
		TEXT("MinigamePlaylistSubsystem: Playlist started with %d games, %d players registered."),
		Config.Games.Num(), PlayerScores.Num());

	// Check if we have enough players immediately
	if (PlayerScores.Num() >= Config.MinPlayers)
	{
		// Enough players -- go straight to intermission before the first game
		SetState(EUWPlaylistState::WaitingForPlayers);
		AdvanceToNextGame();
	}
	else
	{
		SetState(EUWPlaylistState::WaitingForPlayers);
		UE_LOG(LogUWGameplay, Log,
			TEXT("MinigamePlaylistSubsystem: Waiting for players (%d/%d)."),
			PlayerScores.Num(), Config.MinPlayers);
	}

	return true;
}

void UUWMinigamePlaylistSubsystem::AdvanceToNextGame()
{
	if (State == EUWPlaylistState::None || State == EUWPlaylistState::Finished)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("MinigamePlaylistSubsystem::AdvanceToNextGame - No active playlist."));
		return;
	}

	// Increment to next game
	CurrentGameIndex++;

	// Check if playlist is exhausted
	if (CurrentGameIndex >= Config.Games.Num())
	{
		UE_LOG(LogUWGameplay, Log, TEXT("MinigamePlaylistSubsystem: All games completed."));
		ShowFinalResults();
		return;
	}

	// Check if enough players remain
	if (!HasEnoughPlayersForNextRound())
	{
		UE_LOG(LogUWGameplay, Log,
			TEXT("MinigamePlaylistSubsystem: Not enough players for next round (%d remaining, need %d). Skipping to final results."),
			GetRemainingPlayerCount(), Config.FinalRoundMinPlayers);
		ShowFinalResults();
		return;
	}

	BeginIntermission();
}

void UUWMinigamePlaylistSubsystem::EndCurrentGame()
{
	if (State != EUWPlaylistState::Playing)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("MinigamePlaylistSubsystem::EndCurrentGame - Not in Playing state (current: %d)."),
			static_cast<int32>(State));
		return;
	}

	ClearPhaseTimer();

	UE_LOG(LogUWGameplay, Log, TEXT("MinigamePlaylistSubsystem: Game %d ended."), CurrentGameIndex);

	// Process eliminations if this is an elimination round
	if (CurrentGameIndex >= 0 && CurrentGameIndex < Config.Games.Num())
	{
		const FUWPlaylistEntry& CurrentEntry = Config.Games[CurrentGameIndex];
		if (CurrentEntry.bEliminationRound)
		{
			ProcessEliminations();
		}
	}

	// Recalculate placements after all scoring and eliminations
	RecalculatePlacements();

	ShowGameResults();
}

void UUWMinigamePlaylistSubsystem::SkipToFinalResults()
{
	if (State == EUWPlaylistState::None || State == EUWPlaylistState::Finished)
	{
		return;
	}

	ClearPhaseTimer();
	UE_LOG(LogUWGameplay, Log, TEXT("MinigamePlaylistSubsystem: Skipping to final results."));
	ShowFinalResults();
}

void UUWMinigamePlaylistSubsystem::CancelPlaylist()
{
	if (State == EUWPlaylistState::None)
	{
		return;
	}

	ClearPhaseTimer();
	UE_LOG(LogUWGameplay, Log, TEXT("MinigamePlaylistSubsystem: Playlist cancelled."));
	SetState(EUWPlaylistState::Finished);
}

// ============================================================================
// Scoring
// ============================================================================

void UUWMinigamePlaylistSubsystem::RecordGameScore(APlayerController* Player, int32 Score)
{
	if (!Player)
	{
		return;
	}

	FUWPlaylistPlayerScore* Entry = FindPlayerScore(Player);
	if (!Entry)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("MinigamePlaylistSubsystem::RecordGameScore - Player not registered in playlist."));
		return;
	}

	if (Entry->bEliminated)
	{
		UE_LOG(LogUWGameplay, Verbose,
			TEXT("MinigamePlaylistSubsystem::RecordGameScore - Player is eliminated, ignoring score."));
		return;
	}

	// Apply score multiplier from the current game
	int32 Multiplier = 1;
	if (CurrentGameIndex >= 0 && CurrentGameIndex < Config.Games.Num())
	{
		Multiplier = FMath::Max(1, Config.Games[CurrentGameIndex].ScoreMultiplier);
	}

	const int32 AdjustedScore = Score * Multiplier;

	// Add to per-game score for current game
	PadPerGameScores();
	if (CurrentGameIndex >= 0 && CurrentGameIndex < Entry->PerGameScores.Num())
	{
		Entry->PerGameScores[CurrentGameIndex] += AdjustedScore;
	}

	// Add to cumulative total
	Entry->TotalScore += AdjustedScore;

	UE_LOG(LogUWGameplay, Verbose,
		TEXT("MinigamePlaylistSubsystem: Recorded score %d (x%d = %d) for player '%s'. Total: %d."),
		Score, Multiplier, AdjustedScore,
		*Player->GetName(), Entry->TotalScore);
}

void UUWMinigamePlaylistSubsystem::RecordPlacementScores(const TArray<APlayerController*>& RankedPlayers,
	int32 FirstPlaceScore, int32 ScoreDecrement)
{
	for (int32 i = 0; i < RankedPlayers.Num(); ++i)
	{
		APlayerController* PC = RankedPlayers[i];
		if (!PC)
		{
			continue;
		}

		const int32 PlacementScore = FMath::Max(0, FirstPlaceScore - (i * ScoreDecrement));
		RecordGameScore(PC, PlacementScore);
	}
}

// ============================================================================
// Queries
// ============================================================================

TArray<FUWPlaylistPlayerScore> UUWMinigamePlaylistSubsystem::GetStandings() const
{
	return BuildSortedStandings();
}

TArray<FUWPlaylistPlayerScore> UUWMinigamePlaylistSubsystem::GetActiveStandings() const
{
	TArray<FUWPlaylistPlayerScore> Sorted = BuildSortedStandings();
	Sorted.RemoveAll([](const FUWPlaylistPlayerScore& Entry)
	{
		return Entry.bEliminated;
	});
	return Sorted;
}

bool UUWMinigamePlaylistSubsystem::IsPlayerEliminated(APlayerController* Player) const
{
	const FUWPlaylistPlayerScore* Entry = FindPlayerScore(Player);
	return Entry ? Entry->bEliminated : false;
}

bool UUWMinigamePlaylistSubsystem::GetCurrentGame(FUWPlaylistEntry& OutEntry) const
{
	if (CurrentGameIndex >= 0 && CurrentGameIndex < Config.Games.Num())
	{
		OutEntry = Config.Games[CurrentGameIndex];
		return true;
	}
	return false;
}

int32 UUWMinigamePlaylistSubsystem::GetRemainingPlayerCount() const
{
	int32 Count = 0;
	for (const FUWPlaylistPlayerScore& Entry : PlayerScores)
	{
		if (!Entry.bEliminated && Entry.Player.IsValid())
		{
			Count++;
		}
	}
	return Count;
}

bool UUWMinigamePlaylistSubsystem::GetPlayerScore(APlayerController* Player, FUWPlaylistPlayerScore& OutScore) const
{
	const FUWPlaylistPlayerScore* Entry = FindPlayerScore(Player);
	if (Entry)
	{
		OutScore = *Entry;
		return true;
	}
	return false;
}

float UUWMinigamePlaylistSubsystem::GetPhaseTimeRemaining() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}

	const FTimerManager& TimerManager = World->GetTimerManager();
	if (!TimerManager.IsTimerActive(PhaseTimerHandle))
	{
		return 0.0f;
	}

	return TimerManager.GetTimerRemaining(PhaseTimerHandle);
}

// ============================================================================
// Player Management
// ============================================================================

void UUWMinigamePlaylistSubsystem::RegisterPlayer(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	// Check if already registered
	if (FindPlayerScore(Player) != nullptr)
	{
		return;
	}

	FUWPlaylistPlayerScore NewEntry;
	NewEntry.Player = Player;
	NewEntry.TotalScore = 0;
	NewEntry.Placement = PlayerScores.Num() + 1;
	NewEntry.bEliminated = false;
	NewEntry.EliminatedAtGame = -1;
	PlayerScores.Add(MoveTemp(NewEntry));

	// Pad per-game scores to match current game index
	PadPerGameScores();

	UE_LOG(LogUWGameplay, Log,
		TEXT("MinigamePlaylistSubsystem: Registered player '%s'. Total players: %d."),
		*Player->GetName(), PlayerScores.Num());

	// If we're waiting for players, check if we now have enough
	if (State == EUWPlaylistState::WaitingForPlayers && PlayerScores.Num() >= Config.MinPlayers)
	{
		UE_LOG(LogUWGameplay, Log,
			TEXT("MinigamePlaylistSubsystem: Minimum players reached (%d/%d). Advancing."),
			PlayerScores.Num(), Config.MinPlayers);
		AdvanceToNextGame();
	}
}

void UUWMinigamePlaylistSubsystem::UnregisterPlayer(APlayerController* Player)
{
	if (!Player)
	{
		return;
	}

	const int32 RemovedCount = PlayerScores.RemoveAll([Player](const FUWPlaylistPlayerScore& Entry)
	{
		return Entry.Player.Get() == Player;
	});

	if (RemovedCount > 0)
	{
		UE_LOG(LogUWGameplay, Log,
			TEXT("MinigamePlaylistSubsystem: Unregistered player '%s'. Remaining: %d."),
			*Player->GetName(), PlayerScores.Num());

		RecalculatePlacements();

		// Check if we still have enough players to continue
		if (IsPlaylistActive() && !HasEnoughPlayersForNextRound() && State != EUWPlaylistState::FinalResults)
		{
			UE_LOG(LogUWGameplay, Log,
				TEXT("MinigamePlaylistSubsystem: Not enough players remaining after unregister. Ending playlist."));
			SkipToFinalResults();
		}
	}
}

// ============================================================================
// Internal State Transitions
// ============================================================================

void UUWMinigamePlaylistSubsystem::SetState(EUWPlaylistState NewState)
{
	if (State == NewState)
	{
		return;
	}

	const EUWPlaylistState OldState = State;
	State = NewState;

	UE_LOG(LogUWGameplay, Log,
		TEXT("MinigamePlaylistSubsystem: State %d -> %d (GameIndex=%d, Players=%d)."),
		static_cast<int32>(OldState), static_cast<int32>(NewState),
		CurrentGameIndex, GetRemainingPlayerCount());

	OnPlaylistStateChanged.Broadcast(OldState, NewState);
}

void UUWMinigamePlaylistSubsystem::OnPhaseTimerExpired()
{
	switch (State)
	{
	case EUWPlaylistState::WaitingForPlayers:
		// Timer expired while waiting -- check if we have enough players
		if (PlayerScores.Num() >= Config.MinPlayers)
		{
			AdvanceToNextGame();
		}
		break;

	case EUWPlaylistState::Intermission:
		BeginLoadingGame();
		break;

	case EUWPlaylistState::LoadingGame:
		BeginPlaying();
		break;

	case EUWPlaylistState::Playing:
		// Time limit expired for the current game
		EndCurrentGame();
		break;

	case EUWPlaylistState::GameResults:
		// Results screen time expired -- advance to next game
		AdvanceToNextGame();
		break;

	case EUWPlaylistState::FinalResults:
		// Final results done -- mark as finished
		SetState(EUWPlaylistState::Finished);
		break;

	default:
		break;
	}
}

void UUWMinigamePlaylistSubsystem::StartPhaseTimer(float Duration)
{
	UWorld* World = GetWorld();
	if (!World || Duration <= 0.0f)
	{
		return;
	}

	World->GetTimerManager().SetTimer(
		PhaseTimerHandle,
		this,
		&UUWMinigamePlaylistSubsystem::OnPhaseTimerExpired,
		Duration,
		false);

	UE_LOG(LogUWGameplay, Verbose,
		TEXT("MinigamePlaylistSubsystem: Phase timer started (%.1f s)."), Duration);
}

void UUWMinigamePlaylistSubsystem::ClearPhaseTimer()
{
	UWorld* World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(PhaseTimerHandle);
	}
}

// ============================================================================
// Scoring Helpers
// ============================================================================

void UUWMinigamePlaylistSubsystem::RecalculatePlacements()
{
	// Build indices sorted by TotalScore descending
	TArray<int32> SortedIndices;
	SortedIndices.Reserve(PlayerScores.Num());
	for (int32 i = 0; i < PlayerScores.Num(); ++i)
	{
		SortedIndices.Add(i);
	}

	SortedIndices.Sort([this](int32 A, int32 B)
	{
		return PlayerScores[A].TotalScore > PlayerScores[B].TotalScore;
	});

	// Assign placements with tie handling
	for (int32 RankIdx = 0; RankIdx < SortedIndices.Num(); ++RankIdx)
	{
		const int32 PlayerIdx = SortedIndices[RankIdx];

		if (RankIdx > 0)
		{
			const int32 PrevIdx = SortedIndices[RankIdx - 1];
			if (PlayerScores[PlayerIdx].TotalScore == PlayerScores[PrevIdx].TotalScore)
			{
				// Tie -- same placement as previous
				PlayerScores[PlayerIdx].Placement = PlayerScores[PrevIdx].Placement;
				continue;
			}
		}

		// 1-indexed placement
		PlayerScores[PlayerIdx].Placement = RankIdx + 1;
	}
}

TArray<FUWPlaylistPlayerScore> UUWMinigamePlaylistSubsystem::BuildSortedStandings() const
{
	TArray<FUWPlaylistPlayerScore> Sorted = PlayerScores;

	Sorted.Sort([](const FUWPlaylistPlayerScore& A, const FUWPlaylistPlayerScore& B)
	{
		// Active players first, then eliminated
		if (A.bEliminated != B.bEliminated)
		{
			return !A.bEliminated;
		}
		// Higher score first
		if (A.TotalScore != B.TotalScore)
		{
			return A.TotalScore > B.TotalScore;
		}
		// Among eliminated, later elimination = higher placement
		if (A.bEliminated && B.bEliminated)
		{
			return A.EliminatedAtGame > B.EliminatedAtGame;
		}
		return false;
	});

	// Reassign placements in the sorted copy
	for (int32 i = 0; i < Sorted.Num(); ++i)
	{
		if (i > 0 && Sorted[i].TotalScore == Sorted[i - 1].TotalScore
			&& Sorted[i].bEliminated == Sorted[i - 1].bEliminated)
		{
			Sorted[i].Placement = Sorted[i - 1].Placement;
		}
		else
		{
			Sorted[i].Placement = i + 1;
		}
	}

	return Sorted;
}

// ============================================================================
// Elimination
// ============================================================================

void UUWMinigamePlaylistSubsystem::ProcessEliminations()
{
	const int32 EliminateCount = CalculateEliminationCount();
	if (EliminateCount <= 0)
	{
		return;
	}

	// Sort active players by their per-game score for the current game (ascending = worst first)
	struct FPlayerGameScore
	{
		int32 PlayerIndex;
		int32 GameScore;
	};

	TArray<FPlayerGameScore> ActivePlayers;
	for (int32 i = 0; i < PlayerScores.Num(); ++i)
	{
		if (PlayerScores[i].bEliminated || !PlayerScores[i].Player.IsValid())
		{
			continue;
		}

		int32 GameScore = 0;
		if (CurrentGameIndex >= 0 && CurrentGameIndex < PlayerScores[i].PerGameScores.Num())
		{
			GameScore = PlayerScores[i].PerGameScores[CurrentGameIndex];
		}

		ActivePlayers.Add({i, GameScore});
	}

	// Sort ascending by game score (worst performers first)
	ActivePlayers.Sort([](const FPlayerGameScore& A, const FPlayerGameScore& B)
	{
		return A.GameScore < B.GameScore;
	});

	// Eliminate the bottom N, but never go below FinalRoundMinPlayers
	const int32 ActiveCount = ActivePlayers.Num();
	const int32 MaxEliminations = FMath::Max(0, ActiveCount - Config.FinalRoundMinPlayers);
	const int32 ActualEliminations = FMath::Min(EliminateCount, MaxEliminations);

	for (int32 i = 0; i < ActualEliminations; ++i)
	{
		const int32 PlayerIdx = ActivePlayers[i].PlayerIndex;
		FUWPlaylistPlayerScore& ScoreEntry = PlayerScores[PlayerIdx];

		ScoreEntry.bEliminated = true;
		ScoreEntry.EliminatedAtGame = CurrentGameIndex;

		// Calculate their final placement (remaining active + eliminated-before-them + 1)
		const int32 FinalPlacement = ActiveCount - i;

		UE_LOG(LogUWGameplay, Log,
			TEXT("MinigamePlaylistSubsystem: Eliminated player '%s' (game score: %d, placement: %d) at game %d."),
			ScoreEntry.Player.IsValid() ? *ScoreEntry.Player->GetName() : TEXT("(invalid)"),
			ActivePlayers[i].GameScore,
			FinalPlacement,
			CurrentGameIndex);

		// Fire delegate
		OnPlayerEliminated.Broadcast(ScoreEntry.Player.Get(), FinalPlacement);
	}

	if (ActualEliminations > 0)
	{
		UE_LOG(LogUWGameplay, Log,
			TEXT("MinigamePlaylistSubsystem: Eliminated %d players. %d remaining."),
			ActualEliminations, GetRemainingPlayerCount());
	}
}

int32 UUWMinigamePlaylistSubsystem::CalculateEliminationCount() const
{
	if (CurrentGameIndex < 0 || CurrentGameIndex >= Config.Games.Num())
	{
		return 0;
	}

	const FUWPlaylistEntry& CurrentEntry = Config.Games[CurrentGameIndex];
	if (!CurrentEntry.bEliminationRound)
	{
		return 0;
	}

	if (CurrentEntry.EliminateCount > 0)
	{
		return CurrentEntry.EliminateCount;
	}

	// Auto-calculate: eliminate enough to spread evenly across remaining games
	const int32 RemainingPlayers = GetRemainingPlayerCount();
	const int32 RemainingGames = Config.Games.Num() - CurrentGameIndex - 1;

	if (RemainingGames <= 0)
	{
		// Last game -- no elimination (winner takes it)
		return 0;
	}

	// Target: spread eliminations evenly so that by the final round
	// we have FinalRoundMinPlayers left.
	const int32 PlayersToEliminate = RemainingPlayers - Config.FinalRoundMinPlayers;
	if (PlayersToEliminate <= 0)
	{
		return 0;
	}

	// Distribute eliminations across remaining elimination rounds
	int32 RemainingEliminationRounds = 0;
	for (int32 i = CurrentGameIndex; i < Config.Games.Num(); ++i)
	{
		if (Config.Games[i].bEliminationRound)
		{
			RemainingEliminationRounds++;
		}
	}

	if (RemainingEliminationRounds <= 0)
	{
		return 0;
	}

	// Ceiling division for fair distribution
	return FMath::CeilToInt32(static_cast<float>(PlayersToEliminate) / static_cast<float>(RemainingEliminationRounds));
}

// ============================================================================
// Player Helpers
// ============================================================================

FUWPlaylistPlayerScore* UUWMinigamePlaylistSubsystem::FindPlayerScore(APlayerController* Player)
{
	if (!Player)
	{
		return nullptr;
	}

	for (FUWPlaylistPlayerScore& Entry : PlayerScores)
	{
		if (Entry.Player.Get() == Player)
		{
			return &Entry;
		}
	}

	return nullptr;
}

const FUWPlaylistPlayerScore* UUWMinigamePlaylistSubsystem::FindPlayerScore(APlayerController* Player) const
{
	if (!Player)
	{
		return nullptr;
	}

	for (const FUWPlaylistPlayerScore& Entry : PlayerScores)
	{
		if (Entry.Player.Get() == Player)
		{
			return &Entry;
		}
	}

	return nullptr;
}

void UUWMinigamePlaylistSubsystem::GatherCurrentPlayers()
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC)
		{
			RegisterPlayer(PC);
		}
	}
}

void UUWMinigamePlaylistSubsystem::PadPerGameScores()
{
	const int32 RequiredSize = CurrentGameIndex + 1;
	if (RequiredSize <= 0)
	{
		return;
	}

	for (FUWPlaylistPlayerScore& Entry : PlayerScores)
	{
		while (Entry.PerGameScores.Num() < RequiredSize)
		{
			Entry.PerGameScores.Add(0);
		}
	}
}

// ============================================================================
// Game Flow
// ============================================================================

void UUWMinigamePlaylistSubsystem::BeginIntermission()
{
	ClearPhaseTimer();
	SetState(EUWPlaylistState::Intermission);

	if (CurrentGameIndex >= 0 && CurrentGameIndex < Config.Games.Num())
	{
		const FUWPlaylistEntry& NextGame = Config.Games[CurrentGameIndex];
		UE_LOG(LogUWGameplay, Log,
			TEXT("MinigamePlaylistSubsystem: Intermission before game %d/%d: '%s'."),
			CurrentGameIndex + 1, Config.Games.Num(),
			*NextGame.DisplayName.ToString());
	}

	if (Config.IntermissionDuration > 0.0f)
	{
		StartPhaseTimer(Config.IntermissionDuration);
	}
	else
	{
		// No intermission -- go straight to loading
		BeginLoadingGame();
	}
}

void UUWMinigamePlaylistSubsystem::BeginLoadingGame()
{
	ClearPhaseTimer();

	if (CurrentGameIndex < 0 || CurrentGameIndex >= Config.Games.Num())
	{
		UE_LOG(LogUWGameplay, Error,
			TEXT("MinigamePlaylistSubsystem::BeginLoadingGame - Invalid game index %d."),
			CurrentGameIndex);
		ShowFinalResults();
		return;
	}

	const FUWPlaylistEntry& GameEntry = Config.Games[CurrentGameIndex];
	SetState(EUWPlaylistState::LoadingGame);

	// Ensure per-game score slots exist
	PadPerGameScores();

	// Broadcast that the game is about to start
	OnGameStarting.Broadcast(CurrentGameIndex, GameEntry);

	UE_LOG(LogUWGameplay, Log,
		TEXT("MinigamePlaylistSubsystem: Loading game %d '%s' (Mode: %s, TimeLimit: %.0fs)."),
		CurrentGameIndex,
		*GameEntry.DisplayName.ToString(),
		GameEntry.GameModeClass ? *GameEntry.GameModeClass->GetName() : TEXT("(none)"),
		GameEntry.TimeLimitSeconds);

	// If a map change is required, the caller (game mode or framework) should handle
	// the actual server travel. The subsystem signals intent via LoadingGame state
	// and the OnGameStarting delegate. When the map finishes loading, call
	// BeginPlaying() or the phase timer will auto-advance.
	//
	// For same-map games (no MapAsset), transition immediately to Playing.
	if (GameEntry.MapAsset.IsNull())
	{
		// No map change needed -- start playing immediately
		BeginPlaying();
	}
	else
	{
		// Map change requested -- the listener should handle travel.
		// Set a generous timeout so we don't get stuck.
		StartPhaseTimer(30.0f);
	}
}

void UUWMinigamePlaylistSubsystem::BeginPlaying()
{
	ClearPhaseTimer();

	if (CurrentGameIndex < 0 || CurrentGameIndex >= Config.Games.Num())
	{
		ShowFinalResults();
		return;
	}

	const FUWPlaylistEntry& GameEntry = Config.Games[CurrentGameIndex];
	SetState(EUWPlaylistState::Playing);

	UE_LOG(LogUWGameplay, Log,
		TEXT("MinigamePlaylistSubsystem: Game %d '%s' is now PLAYING."),
		CurrentGameIndex, *GameEntry.DisplayName.ToString());

	// Start the game time limit if configured
	if (GameEntry.TimeLimitSeconds > 0.0f)
	{
		StartPhaseTimer(GameEntry.TimeLimitSeconds);
	}
}

void UUWMinigamePlaylistSubsystem::ShowGameResults()
{
	ClearPhaseTimer();
	SetState(EUWPlaylistState::GameResults);

	const TArray<FUWPlaylistPlayerScore> Standings = GetStandings();

	// Broadcast game ended
	OnGameEnded.Broadcast(CurrentGameIndex, Standings);

	UE_LOG(LogUWGameplay, Log,
		TEXT("MinigamePlaylistSubsystem: Showing results for game %d. Top player: '%s' (%d pts)."),
		CurrentGameIndex,
		(Standings.Num() > 0 && Standings[0].Player.IsValid()) ? *Standings[0].Player->GetName() : TEXT("(none)"),
		Standings.Num() > 0 ? Standings[0].TotalScore : 0);

	if (Config.ResultsDuration > 0.0f)
	{
		StartPhaseTimer(Config.ResultsDuration);
	}
	else
	{
		// No results delay -- advance immediately
		AdvanceToNextGame();
	}
}

void UUWMinigamePlaylistSubsystem::ShowFinalResults()
{
	ClearPhaseTimer();

	// Final placement calculation
	RecalculatePlacements();

	SetState(EUWPlaylistState::FinalResults);

	const TArray<FUWPlaylistPlayerScore> FinalStandings = GetStandings();

	// Log final standings
	UE_LOG(LogUWGameplay, Log, TEXT("MinigamePlaylistSubsystem: === FINAL STANDINGS ==="));
	for (const FUWPlaylistPlayerScore& Entry : FinalStandings)
	{
		UE_LOG(LogUWGameplay, Log,
			TEXT("  #%d: '%s' — %d pts%s"),
			Entry.Placement,
			Entry.Player.IsValid() ? *Entry.Player->GetName() : TEXT("(disconnected)"),
			Entry.TotalScore,
			Entry.bEliminated ? *FString::Printf(TEXT(" (eliminated at game %d)"), Entry.EliminatedAtGame) : TEXT(""));
	}

	// Broadcast completion
	OnPlaylistCompleted.Broadcast(FinalStandings);

	// Start final results timer
	const float FinalDuration = Config.FinalResultsDuration > 0.0f ? Config.FinalResultsDuration : 12.0f;
	StartPhaseTimer(FinalDuration);
}

bool UUWMinigamePlaylistSubsystem::HasEnoughPlayersForNextRound() const
{
	const int32 RemainingPlayers = GetRemainingPlayerCount();

	// Check against final round minimum
	if (RemainingPlayers < Config.FinalRoundMinPlayers)
	{
		return false;
	}

	// At least 1 player needed
	return RemainingPlayers >= 1;
}
