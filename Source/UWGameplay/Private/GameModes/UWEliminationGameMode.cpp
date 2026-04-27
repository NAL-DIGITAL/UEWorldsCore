// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWEliminationGameMode.h"
#include "UWGameplay.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Core/UWGameplayTags.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"

AUWEliminationGameMode::AUWEliminationGameMode()
{
	// Default to team elimination
	NumTeams = 2;
	PrimaryActorTick.bCanEverTick = true;

	// No auto-respawn in elimination
	RespawnDelay = 0.0f;
}

void AUWEliminationGameMode::BeginPlay()
{
	// Adjust NumTeams based on variant
	if (EliminationType == EUWEliminationType::FFA)
	{
		NumTeams = 0;
	}
	else
	{
		NumTeams = 2;
	}

	Super::BeginPlay();
}

void AUWEliminationGameMode::InitGameState()
{
	Super::InitGameState();

	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		// Time limit is per-round, not per-match, so set match time limit to 0
		UWGS->MatchTimeLimit = 0.0f;
		UWGS->ScoreLimit = 0; // We use round wins, not score limit
	}

	// Initialize round wins
	RoundWinsMap.Empty();
	if (EliminationType == EUWEliminationType::Team)
	{
		for (int32 i = 1; i <= NumTeams; ++i)
		{
			RoundWinsMap.Add(i, 0);
		}
	}
}

void AUWEliminationGameMode::StartMatch()
{
	Super::StartMatch();
	StartNewRound();
}

void AUWEliminationGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (RoundState == EUWRoundState::Active)
	{
		CheckRoundEndConditions();
	}
}

void AUWEliminationGameMode::OnPlayerDeath(AController* Player, AActor* Killer)
{
	if (!Player || RoundState != EUWRoundState::Active)
	{
		return;
	}

	// Decrement lives
	TWeakObjectPtr<AController> WeakPlayer(Player);
	if (int32* Lives = PlayerLivesMap.Find(WeakPlayer))
	{
		(*Lives)--;

		AUWPlayerState* VictimPS = Cast<AUWPlayerState>(Player->PlayerState);

		if (*Lives <= 0)
		{
			// Player is eliminated - do NOT respawn
			AUWPlayerState* KillerPS = nullptr;
			if (Killer)
			{
				if (APawn* KillerPawn = Cast<APawn>(Killer))
				{
					if (AController* KillerController = KillerPawn->GetController())
					{
						KillerPS = Cast<AUWPlayerState>(KillerController->PlayerState);
					}
				}
				else if (AController* KillerController = Cast<AController>(Killer))
				{
					KillerPS = Cast<AUWPlayerState>(KillerController->PlayerState);
				}
			}

			int32 Remaining = GetTotalAlivePlayers();

			if (VictimPS)
			{
				OnPlayerEliminated.Broadcast(VictimPS, KillerPS, Remaining);
				K2_OnPlayerEliminated(VictimPS, KillerPS);
			}

			// Award elimination points to killer
			if (KillerPS && KillerPS != VictimPS)
			{
				KillerPS->AddScore(EliminationPoints);
			}

			UE_LOG(LogUWGameplay, Log, TEXT("Elimination: %s eliminated. %d players remain."),
				VictimPS ? *VictimPS->GetPlayerName() : TEXT("Unknown"), Remaining);
		}
		else
		{
			// Player has lives remaining, schedule respawn
			// Use base class respawn with a short delay — weak pointer guards against disconnect
			FTimerHandle& Timer = RespawnTimers.FindOrAdd(Player);
			TWeakObjectPtr<AController> WeakPlayerForRespawn(Player);
			GetWorldTimerManager().SetTimer(Timer, [this, WeakPlayerForRespawn]()
			{
				if (AController* P = WeakPlayerForRespawn.Get())
				{
					if (RoundState == EUWRoundState::Active)
					{
						RespawnPlayer(P);
					}
				}
			}, 3.0f, false);
		}
	}
}

void AUWEliminationGameMode::OnGameEvent(const FUWScoreEventData& Event)
{
	// Route kill events to ProcessKill for stat tracking but don't respawn via base
	if (Event.EventType.MatchesTag(UWTags::Score_Kill))
	{
		AUWGameStateBase* UWGS = GetUWGameState();
		if (UWGS)
		{
			AUWPlayerState* KillerPS = Event.Instigator.IsValid()
				? Cast<AUWPlayerState>(Event.Instigator.Get()) : nullptr;
			AUWPlayerState* VictimPS = Event.Victim.IsValid()
				? Cast<AUWPlayerState>(Event.Victim.Get()) : nullptr;
			const bool bHeadshot = Event.ContextTags.HasTag(UWTags::Context_Kill_Headshot);
			UWGS->ProcessKill(KillerPS, VictimPS, bHeadshot);
		}
		return;
	}

	Super::OnGameEvent(Event);
}

// ========== State Queries ==========

int32 AUWEliminationGameMode::GetPlayerLives(AController* Player) const
{
	if (!Player)
	{
		return 0;
	}
	TWeakObjectPtr<AController> WeakPlayer(const_cast<AController*>(Player));
	const int32* Lives = PlayerLivesMap.Find(WeakPlayer);
	return Lives ? *Lives : 0;
}

bool AUWEliminationGameMode::IsPlayerAlive(AController* Player) const
{
	return GetPlayerLives(Player) > 0;
}

int32 AUWEliminationGameMode::GetAlivePlayersOnTeam(int32 TeamId) const
{
	int32 Count = 0;
	for (const TPair<TWeakObjectPtr<AController>, int32>& Pair : PlayerLivesMap)
	{
		if (Pair.Value <= 0)
		{
			continue;
		}

		AController* Controller = Pair.Key.Get();
		if (!Controller)
		{
			continue;
		}

		AUWPlayerState* PS = Cast<AUWPlayerState>(Controller->PlayerState);
		if (PS && PS->GetTeamId() == TeamId)
		{
			Count++;
		}
	}
	return Count;
}

int32 AUWEliminationGameMode::GetTotalAlivePlayers() const
{
	int32 Count = 0;
	for (const TPair<TWeakObjectPtr<AController>, int32>& Pair : PlayerLivesMap)
	{
		if (Pair.Value > 0 && Pair.Key.IsValid())
		{
			Count++;
		}
	}
	return Count;
}

int32 AUWEliminationGameMode::GetRoundWins(int32 TeamId) const
{
	const int32* Wins = RoundWinsMap.Find(TeamId);
	return Wins ? *Wins : 0;
}

float AUWEliminationGameMode::GetRemainingRoundTime() const
{
	if (RoundTimeLimit <= 0.0f || RoundState != EUWRoundState::Active)
	{
		return -1.0f;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0f;
	}

	float Elapsed = World->GetTimeSeconds() - RoundStartTime;
	return FMath::Max(0.0f, RoundTimeLimit - Elapsed);
}

// ========== Internal ==========

void AUWEliminationGameMode::StartNewRound()
{
	CurrentRound++;
	RoundState = EUWRoundState::Active;
	RoundStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

	ResetPlayerLives();
	RespawnAllPlayers();

	// Set round timer
	if (RoundTimeLimit > 0.0f)
	{
		GetWorldTimerManager().SetTimer(RoundTimerHandle, this,
			&AUWEliminationGameMode::OnRoundTimerExpired, RoundTimeLimit, false);
	}

	OnRoundStart.Broadcast(CurrentRound, RoundsToWin);
	K2_OnRoundStart(CurrentRound);

	UE_LOG(LogUWGameplay, Log, TEXT("Elimination: Round %d started"), CurrentRound);
}

void AUWEliminationGameMode::EndRound(int32 WinningTeamOrPlayerId, bool bTimerExpired)
{
	RoundState = EUWRoundState::PostRound;

	// Clear round timer
	GetWorldTimerManager().ClearTimer(RoundTimerHandle);

	// Record round win
	if (WinningTeamOrPlayerId > 0)
	{
		if (int32* Wins = RoundWinsMap.Find(WinningTeamOrPlayerId))
		{
			(*Wins)++;
		}
		else
		{
			RoundWinsMap.Add(WinningTeamOrPlayerId, 1);
		}

		// Update team stats round wins if team mode
		if (EliminationType == EUWEliminationType::Team)
		{
			AUWGameStateBase* UWGS = GetUWGameState();
			if (UWGS)
			{
				UWGS->AddTeamScore(WinningTeamOrPlayerId, 1);
			}
		}

		// Award round win points to all players on the winning team
		if (EliminationType == EUWEliminationType::Team)
		{
			AUWGameStateBase* UWGS = GetUWGameState();
			if (UWGS)
			{
				TArray<AUWPlayerState*> WinningPlayers = UWGS->GetPlayersOnTeam(WinningTeamOrPlayerId);
				for (AUWPlayerState* PS : WinningPlayers)
				{
					PS->AddScore(RoundWinPoints);
				}
			}
		}
		else
		{
			// FFA: award to the specific player
			for (const TPair<TWeakObjectPtr<AController>, int32>& Pair : PlayerLivesMap)
			{
				AController* Controller = Pair.Key.Get();
				if (Controller && GetFFAPlayerId(Controller) == WinningTeamOrPlayerId)
				{
					if (AUWPlayerState* PS = Cast<AUWPlayerState>(Controller->PlayerState))
					{
						PS->AddScore(RoundWinPoints);
					}
					break;
				}
			}
		}
	}

	OnRoundEnd.Broadcast(CurrentRound, WinningTeamOrPlayerId, bTimerExpired);
	K2_OnRoundEnd(CurrentRound, WinningTeamOrPlayerId);

	UE_LOG(LogUWGameplay, Log, TEXT("Elimination: Round %d ended. Winner: %d%s"),
		CurrentRound, WinningTeamOrPlayerId, bTimerExpired ? TEXT(" (timer)") : TEXT(""));

	// Check if match is over
	if (CheckMatchWinConditions())
	{
		return;
	}

	// Check max rounds
	if (MaxRounds > 0 && CurrentRound >= MaxRounds)
	{
		// Determine overall winner based on most round wins
		int32 BestId = 0;
		int32 BestWins = 0;
		for (const TPair<int32, int32>& Pair : RoundWinsMap)
		{
			if (Pair.Value > BestWins)
			{
				BestWins = Pair.Value;
				BestId = Pair.Key;
			}
		}

		RoundState = EUWRoundState::MatchOver;
		OnMatchWinner.Broadcast(BestId, BestWins);
		K2_OnMatchWinner(BestId);
		EndMatch();
		return;
	}

	// Schedule next round after break
	GetWorldTimerManager().SetTimer(InterRoundTimerHandle, [this]()
	{
		StartNewRound();
	}, InterRoundBreakTime, false);
}

void AUWEliminationGameMode::ResetPlayerLives()
{
	PlayerLivesMap.Empty();

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC)
		{
			TWeakObjectPtr<AController> WeakPC(PC);
			PlayerLivesMap.Add(WeakPC, LivesPerRound);
		}
	}
}

void AUWEliminationGameMode::RespawnAllPlayers()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (PC)
		{
			RespawnPlayer(PC);
		}
	}
}

void AUWEliminationGameMode::CheckRoundEndConditions()
{
	if (RoundState != EUWRoundState::Active)
	{
		return;
	}

	if (EliminationType == EUWEliminationType::Team)
	{
		// Check if only one team has alive players
		int32 TeamsAlive = 0;
		int32 LastAliveTeam = 0;

		for (int32 TeamIdx = 1; TeamIdx <= NumTeams; ++TeamIdx)
		{
			if (GetAlivePlayersOnTeam(TeamIdx) > 0)
			{
				TeamsAlive++;
				LastAliveTeam = TeamIdx;
			}
		}

		if (TeamsAlive <= 1)
		{
			EndRound(LastAliveTeam, false);
		}
	}
	else
	{
		// FFA: Check if only one player remains
		int32 AlivePlayers = GetTotalAlivePlayers();
		if (AlivePlayers <= 1)
		{
			// Find the last alive player
			int32 WinnerId = 0;
			for (const TPair<TWeakObjectPtr<AController>, int32>& Pair : PlayerLivesMap)
			{
				if (Pair.Value > 0 && Pair.Key.IsValid())
				{
					WinnerId = GetFFAPlayerId(Pair.Key.Get());
					break;
				}
			}
			EndRound(WinnerId, false);
		}
	}
}

bool AUWEliminationGameMode::CheckMatchWinConditions()
{
	for (const TPair<int32, int32>& Pair : RoundWinsMap)
	{
		if (Pair.Value >= RoundsToWin)
		{
			RoundState = EUWRoundState::MatchOver;
			OnMatchWinner.Broadcast(Pair.Key, Pair.Value);
			K2_OnMatchWinner(Pair.Key);
			EndMatch();
			return true;
		}
	}
	return false;
}

void AUWEliminationGameMode::OnRoundTimerExpired()
{
	if (RoundState != EUWRoundState::Active)
	{
		return;
	}

	int32 WinnerId = DetermineTimerExpiredWinner();
	EndRound(WinnerId, true);
}

int32 AUWEliminationGameMode::DetermineTimerExpiredWinner() const
{
	if (EliminationType == EUWEliminationType::Team)
	{
		// Team with most alive players wins. Tie = team with most kills wins
		int32 BestTeam = 0;
		int32 BestAlive = 0;
		int32 BestKills = 0;

		AUWGameStateBase* UWGS = GetUWGameState();

		for (int32 TeamIdx = 1; TeamIdx <= NumTeams; ++TeamIdx)
		{
			int32 Alive = GetAlivePlayersOnTeam(TeamIdx);
			int32 TeamKills = 0;

			if (UWGS)
			{
				FUWTeamStats Stats = UWGS->GetTeamStats(TeamIdx);
				TeamKills = Stats.Kills;
			}

			if (Alive > BestAlive || (Alive == BestAlive && TeamKills > BestKills))
			{
				BestAlive = Alive;
				BestKills = TeamKills;
				BestTeam = TeamIdx;
			}
		}

		return BestTeam;
	}
	else
	{
		// FFA: Player with most lives remaining, then most kills
		int32 BestId = 0;
		int32 BestLives = 0;
		int32 BestKills = 0;

		for (const TPair<TWeakObjectPtr<AController>, int32>& Pair : PlayerLivesMap)
		{
			AController* Controller = Pair.Key.Get();
			if (!Controller)
			{
				continue;
			}

			int32 PlayerKills = 0;
			if (AUWPlayerState* PS = Cast<AUWPlayerState>(Controller->PlayerState))
			{
				PlayerKills = PS->GetKills();
			}

			int32 PlayerId = GetFFAPlayerId(Controller);

			if (Pair.Value > BestLives || (Pair.Value == BestLives && PlayerKills > BestKills))
			{
				BestLives = Pair.Value;
				BestKills = PlayerKills;
				BestId = PlayerId;
			}
		}

		return BestId;
	}
}

int32 AUWEliminationGameMode::GetFFAPlayerId(AController* Player) const
{
	if (!Player || !Player->PlayerState)
	{
		return 0;
	}

	// Use the PlayerState's PlayerId which is unique per player
	return Player->PlayerState->GetPlayerId();
}
