// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWGameModeBase.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Character/UWCharacter.h"
#include "GameModes/UWPlayerStart.h"
#include "GameModes/UWScoreHUD.h"
#include "Core/UWGameplayTags.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"

AUWGameModeBase::AUWGameModeBase()
{
	GameStateClass = AUWGameStateBase::StaticClass();
	PlayerStateClass = AUWPlayerState::StaticClass();
	DefaultPawnClass = AUWCharacter::StaticClass();
	HUDClass = AUWScoreHUD::StaticClass();
}

void AUWGameModeBase::BeginPlay()
{
	Super::BeginPlay();
}

void AUWGameModeBase::InitGameState()
{
	Super::InitGameState();

	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->InitializeTeams(NumTeams);
	}
}

AUWGameStateBase* AUWGameModeBase::GetUWGameState() const
{
	return Cast<AUWGameStateBase>(GameState);
}

void AUWGameModeBase::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	// Assign to team if team game
	if (IsTeamGame())
	{
		int32 Team = ChooseTeamForPlayer(NewPlayer);
		AssignPlayerToTeam(NewPlayer, Team);
	}

	// Check if we can auto-start
	if (bAutoStartMatch && CanStartMatch())
	{
		if (AUWGameStateBase* UWGS = GetUWGameState())
		{
			if (UWGS->GetMatchState() == EUWMatchState::WaitingToStart)
			{
				// Start warmup
				UWGS->SetMatchState(EUWMatchState::Warmup);

				GetWorldTimerManager().SetTimer(WarmupTimerHandle, [this]()
				{
					StartMatch();
				}, WarmupTime, false);
			}
		}
	}
}

void AUWGameModeBase::Logout(AController* Exiting)
{
	// Clear respawn timer
	if (FTimerHandle* Timer = RespawnTimers.Find(Exiting))
	{
		GetWorldTimerManager().ClearTimer(*Timer);
		RespawnTimers.Remove(Exiting);
	}

	Super::Logout(Exiting);
}

APlayerController* AUWGameModeBase::SpawnPlayerController(ENetRole InRemoteRole, const FString& Options)
{
	return Super::SpawnPlayerController(InRemoteRole, Options);
}

bool AUWGameModeBase::CanStartMatch()
{
	return GetNumPlayers() >= MinPlayersToStart;
}

void AUWGameModeBase::StartMatch()
{
	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->SetMatchState(EUWMatchState::InProgress);
	}

	// Reset all player stats
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			if (AUWPlayerState* PS = Cast<AUWPlayerState>(PC->PlayerState))
			{
				PS->ResetStats();
			}
		}
	}
}

void AUWGameModeBase::EndMatch()
{
	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->SetMatchState(EUWMatchState::PostMatch);
	}
}

void AUWGameModeBase::RestartMatch()
{
	// Reset game state
	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->InitializeTeams(NumTeams);
		UWGS->SetMatchState(EUWMatchState::WaitingToStart);
	}

	// Reset all players
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			if (AUWPlayerState* PS = Cast<AUWPlayerState>(PC->PlayerState))
			{
				PS->ResetStats();
			}
			RespawnPlayer(PC);
		}
	}

	// Check auto-start
	if (bAutoStartMatch && CanStartMatch())
	{
		if (AUWGameStateBase* UWGS = GetUWGameState())
		{
			UWGS->SetMatchState(EUWMatchState::Warmup);
			GetWorldTimerManager().SetTimer(WarmupTimerHandle, [this]()
			{
				StartMatch();
			}, WarmupTime, false);
		}
	}
}

int32 AUWGameModeBase::ChooseTeamForPlayer(AController* Player)
{
	if (!IsTeamGame())
	{
		return UWTeam::None;
	}

	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS)
	{
		return UWTeam::Team1;
	}

	// Find team with fewest players
	int32 BestTeam = UWTeam::Team1;
	int32 MinPlayers = INT_MAX;

	for (int32 i = 1; i <= NumTeams; ++i)
	{
		int32 PlayerCount = UWGS->GetPlayerCountOnTeam(i);

		if (PlayerCount < MinPlayers)
		{
			MinPlayers = PlayerCount;
			BestTeam = i;
		}
	}

	return BestTeam;
}

void AUWGameModeBase::AssignPlayerToTeam(AController* Player, int32 TeamId)
{
	if (!Player)
	{
		return;
	}

	if (AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState))
	{
		PS->SetTeamId(TeamId);
	}
}

AActor* AUWGameModeBase::FindPlayerStart_Implementation(AController* Player, const FString& IncomingName)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return Super::FindPlayerStart_Implementation(Player, IncomingName);
	}

	// Find best UWPlayerStart
	AUWPlayerStart* BestStart = nullptr;
	float BestScore = -MAX_FLT;

	for (TActorIterator<AUWPlayerStart> It(World); It; ++It)
	{
		AUWPlayerStart* Start = *It;
		if (!Start)
		{
			continue;
		}

		float Score = Start->GetSpawnScore(Player);
		if (Score > BestScore)
		{
			BestScore = Score;
			BestStart = Start;
		}
	}

	if (BestStart)
	{
		return BestStart;
	}

	// Fallback to default
	return Super::FindPlayerStart_Implementation(Player, IncomingName);
}

void AUWGameModeBase::RespawnPlayer(AController* Player)
{
	if (!Player)
	{
		return;
	}

	// Clear any existing respawn timer
	if (FTimerHandle* Timer = RespawnTimers.Find(Player))
	{
		GetWorldTimerManager().ClearTimer(*Timer);
	}

	// Find spawn point and respawn
	AActor* StartSpot = FindPlayerStart(Player);
	if (StartSpot)
	{
		RestartPlayerAtPlayerStart(Player, StartSpot);
	}
}

void AUWGameModeBase::OnGameEvent(const FUWScoreEventData& Event)
{
	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS)
	{
		return;
	}

	// Route kill events to the existing ProcessKill pipeline
	if (Event.EventType.MatchesTag(UWTags::Score_Kill))
	{
		AUWPlayerState* KillerPS = Event.Instigator.IsValid()
			? Cast<AUWPlayerState>(Event.Instigator.Get()) : nullptr;
		AUWPlayerState* VictimPS = Event.Victim.IsValid()
			? Cast<AUWPlayerState>(Event.Victim.Get()) : nullptr;

		const bool bHeadshot = Event.ContextTags.HasTag(UWTags::Context_Kill_Headshot);
		UWGS->ProcessKill(KillerPS, VictimPS, bHeadshot);
	}
	// Subclasses can override to handle additional event types (Objective, Custom, etc.)
}

PRAGMA_DISABLE_DEPRECATION_WARNINGS
void AUWGameModeBase::OnPlayerKilled(AController* Killer, AController* Victim, bool bHeadshot)
{
	// Deprecated wrapper — build an FUWScoreEventData and route through OnGameEvent.
	FUWScoreEventData Event;
	Event.EventType = UWTags::Score_Kill;
	Event.Instigator = Killer ? Killer->PlayerState : nullptr;
	Event.Victim = Victim ? Victim->PlayerState : nullptr;
	Event.Timestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (bHeadshot)
	{
		Event.ContextTags.AddTag(UWTags::Context_Kill_Headshot);
	}
	OnGameEvent(Event);
}
PRAGMA_ENABLE_DEPRECATION_WARNINGS

void AUWGameModeBase::OnPlayerDeath(AController* Player, AActor* Killer)
{
	if (!Player)
	{
		return;
	}

	AUWGameStateBase* UWGS = GetUWGameState();

	// Only respawn during active match
	if (UWGS && UWGS->IsMatchInProgress())
	{
		// Schedule respawn
		FTimerHandle& Timer = RespawnTimers.FindOrAdd(Player);
		GetWorldTimerManager().SetTimer(Timer, [this, Player]()
		{
			HandleRespawn(Player);
		}, RespawnDelay, false);
	}
}

void AUWGameModeBase::HandleRespawn(AController* Player)
{
	RespawnTimers.Remove(Player);
	RespawnPlayer(Player);
}

void AUWGameModeBase::TickWarmup(float DeltaTime)
{
	// Can be overridden for warmup logic
}
