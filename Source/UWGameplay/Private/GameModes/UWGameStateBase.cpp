// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "Net/Core/PushModel/PushModel.h"
#include "TimerManager.h"

AUWGameStateBase::AUWGameStateBase()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = true;
}

void AUWGameStateBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	FDoRepLifetimeParams PushParams;
	PushParams.bIsPushBased = true;

	DOREPLIFETIME_WITH_PARAMS(AUWGameStateBase, bTeamGame, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWGameStateBase, NumTeams, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWGameStateBase, MatchState, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWGameStateBase, TeamStats, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWGameStateBase, MatchStartTime, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWGameStateBase, MatchTimeLimit, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWGameStateBase, ScoreLimit, PushParams);
	DOREPLIFETIME_WITH_PARAMS(AUWGameStateBase, bFirstBloodOccurred, PushParams);
}

void AUWGameStateBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Win condition checks are now event-driven via RequestWinConditionCheck().
	// Only process the debounced pending flag here — no per-tick scanning.
	if (HasAuthority() && MatchState == EUWMatchState::InProgress && bWinCheckPending)
	{
		bWinCheckPending = false;
		CheckWinConditions();
	}
}

void AUWGameStateBase::SetMatchState(EUWMatchState NewState)
{
	if (MatchState != NewState)
	{
		MatchState = NewState;
		MARK_PROPERTY_DIRTY_FROM_NAME(AUWGameStateBase, MatchState, this);

		if (NewState == EUWMatchState::InProgress)
		{
			MatchStartTime = GetServerWorldTimeSeconds();
			MARK_PROPERTY_DIRTY_FROM_NAME(AUWGameStateBase, MatchStartTime, this);

			// Set up a one-shot timer for time-limit expiry instead of checking every tick
			if (MatchTimeLimit > 0.0f)
			{
				GetWorldTimerManager().SetTimer(
					TimeLimitTimerHandle,
					this,
					&AUWGameStateBase::OnTimeLimitExpired,
					MatchTimeLimit,
					false // not looping
				);
			}
		}
		else
		{
			// Clear the timer when leaving InProgress
			GetWorldTimerManager().ClearTimer(TimeLimitTimerHandle);
		}

		OnMatchStateChanged.Broadcast(NewState);
	}
}

void AUWGameStateBase::OnTimeLimitExpired()
{
	if (HasAuthority() && MatchState == EUWMatchState::InProgress)
	{
		SetMatchState(EUWMatchState::PostMatch);
	}
}

void AUWGameStateBase::RequestWinConditionCheck()
{
	if (HasAuthority() && MatchState == EUWMatchState::InProgress)
	{
		// Set the flag — will be processed once in Tick, coalescing multiple requests per frame
		bWinCheckPending = true;
	}
}

float AUWGameStateBase::GetElapsedMatchTime() const
{
	if (MatchState != EUWMatchState::InProgress && MatchState != EUWMatchState::PostMatch)
	{
		return 0.0f;
	}
	return GetServerWorldTimeSeconds() - MatchStartTime;
}

float AUWGameStateBase::GetRemainingMatchTime() const
{
	if (MatchTimeLimit <= 0.0f)
	{
		return -1.0f; // No limit
	}
	return FMath::Max(0.0f, MatchTimeLimit - GetElapsedMatchTime());
}

void AUWGameStateBase::InitializeTeams(int32 InNumTeams)
{
	bTeamGame = InNumTeams > 0;
	NumTeams = InNumTeams;
	TeamStats.Empty();

	for (int32 i = 1; i <= NumTeams; ++i)
	{
		FUWTeamStats NewTeam;
		NewTeam.TeamId = i;
		TeamStats.Add(NewTeam);
	}

	MARK_PROPERTY_DIRTY_FROM_NAME(AUWGameStateBase, bTeamGame, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWGameStateBase, NumTeams, this);
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWGameStateBase, TeamStats, this);
}

FUWTeamStats AUWGameStateBase::GetTeamStats(int32 TeamId) const
{
	for (const FUWTeamStats& Team : TeamStats)
	{
		if (Team.TeamId == TeamId)
		{
			return Team;
		}
	}
	return FUWTeamStats();
}

int32 AUWGameStateBase::GetTeamScore(int32 TeamId) const
{
	return GetTeamStats(TeamId).Score;
}

void AUWGameStateBase::AddTeamScore(int32 TeamId, int32 Amount)
{
	for (FUWTeamStats& Team : TeamStats)
	{
		if (Team.TeamId == TeamId)
		{
			Team.Score += Amount;
			MARK_PROPERTY_DIRTY_FROM_NAME(AUWGameStateBase, TeamStats, this);
			OnTeamScoreChanged.Broadcast(TeamId, Team.Score, Amount);

			// Score changed — request a debounced win condition check
			RequestWinConditionCheck();
			return;
		}
	}
}

TArray<AUWPlayerState*> AUWGameStateBase::GetPlayersOnTeam(int32 TeamId) const
{
	TArray<AUWPlayerState*> Result;
	for (APlayerState* PS : PlayerArray)
	{
		if (AUWPlayerState* UWPS = Cast<AUWPlayerState>(PS))
		{
			if (UWPS->GetTeamId() == TeamId)
			{
				Result.Add(UWPS);
			}
		}
	}
	return Result;
}

int32 AUWGameStateBase::GetPlayerCountOnTeam(int32 TeamId) const
{
	return GetPlayersOnTeam(TeamId).Num();
}

int32 AUWGameStateBase::GetLeadingTeam() const
{
	int32 BestTeam = UWTeam::None;
	int32 BestScore = INT_MIN;

	for (const FUWTeamStats& Team : TeamStats)
	{
		if (Team.Score > BestScore)
		{
			BestScore = Team.Score;
			BestTeam = Team.TeamId;
		}
	}
	return BestTeam;
}

TArray<AUWPlayerState*> AUWGameStateBase::GetAllUWPlayerStates() const
{
	TArray<AUWPlayerState*> Result;
	for (APlayerState* PS : PlayerArray)
	{
		if (AUWPlayerState* UWPS = Cast<AUWPlayerState>(PS))
		{
			Result.Add(UWPS);
		}
	}
	return Result;
}

AUWPlayerState* AUWGameStateBase::GetLeadingPlayer() const
{
	AUWPlayerState* Best = nullptr;
	int32 BestScore = INT_MIN;

	for (APlayerState* PS : PlayerArray)
	{
		if (AUWPlayerState* UWPS = Cast<AUWPlayerState>(PS))
		{
			if (UWPS->GetTotalScore() > BestScore)
			{
				BestScore = UWPS->GetTotalScore();
				Best = UWPS;
			}
		}
	}
	return Best;
}

TArray<AUWPlayerState*> AUWGameStateBase::GetPlayersByScore() const
{
	TArray<AUWPlayerState*> Result = GetAllUWPlayerStates();
	Result.Sort([](const AUWPlayerState& A, const AUWPlayerState& B)
	{
		return A.GetTotalScore() > B.GetTotalScore();
	});
	return Result;
}

void AUWGameStateBase::ProcessKill(AUWPlayerState* Killer, AUWPlayerState* Victim, bool bHeadshot)
{
	if (!Victim)
	{
		return;
	}

	bool bSuicide = !Killer || Killer == Victim;
	bool bTeamkill = !bSuicide && bTeamGame && Killer->IsSameTeam(Victim);

	// Update victim stats
	Victim->RecordDeath(Killer);

	if (!bSuicide)
	{
		// Update killer stats
		Killer->RecordKill(Victim, bHeadshot);

		// Calculate points
		int32 Points = 0;
		if (bTeamkill)
		{
			Points = -ScoreConfig.TeamkillPenalty;
		}
		else
		{
			Points = ScoreConfig.KillPoints;
			if (bHeadshot)
			{
				Points += ScoreConfig.HeadshotBonus;
			}

			// Check for streak bonuses
			int32 Streak = Killer->GetCurrentStreak();
			if (const int32* StreakBonus = ScoreConfig.StreakBonuses.Find(Streak))
			{
				Points += *StreakBonus;
			}
		}

		Killer->AddScore(Points);

		// Update team score (AddTeamScore already calls RequestWinConditionCheck)
		if (bTeamGame && !bTeamkill)
		{
			AddTeamScore(Killer->GetTeamId(), 1);
		}

		// First blood
		if (!bFirstBloodOccurred && !bTeamkill)
		{
			NotifyFirstBlood(Killer);
		}
	}
	else
	{
		// Suicide penalty
		Victim->AddScore(-ScoreConfig.SuicidePenalty);
	}

	// Death penalty
	Victim->AddScore(-ScoreConfig.DeathPenalty);

	// Broadcast kill event
	OnKill.Broadcast(Killer, Victim, bHeadshot);

	// Player score changed — request win condition check for non-team modes
	// (team modes already trigger via AddTeamScore above)
	if (!bTeamGame)
	{
		RequestWinConditionCheck();
	}
}

void AUWGameStateBase::NotifyFirstBlood(AUWPlayerState* Killer)
{
	if (bFirstBloodOccurred || !Killer)
	{
		return;
	}

	bFirstBloodOccurred = true;
	MARK_PROPERTY_DIRTY_FROM_NAME(AUWGameStateBase, bFirstBloodOccurred, this);
	Killer->AddScore(ScoreConfig.FirstBloodBonus);
	OnFirstBlood.Broadcast(Killer);
}

void AUWGameStateBase::CheckWinConditions()
{
	// Time limit is now handled by OnTimeLimitExpired() timer — no need to check here.

	// Check score limit
	if (ScoreLimit > 0)
	{
		if (bTeamGame)
		{
			for (const FUWTeamStats& Team : TeamStats)
			{
				if (Team.Score >= ScoreLimit)
				{
					SetMatchState(EUWMatchState::PostMatch);
					return;
				}
			}
		}
		else
		{
			for (APlayerState* PS : PlayerArray)
			{
				if (AUWPlayerState* UWPS = Cast<AUWPlayerState>(PS))
				{
					if (UWPS->GetTotalScore() >= ScoreLimit)
					{
						SetMatchState(EUWMatchState::PostMatch);
						return;
					}
				}
			}
		}
	}
}

void AUWGameStateBase::OnRep_MatchState()
{
	OnMatchStateChanged.Broadcast(MatchState);
}

void AUWGameStateBase::OnRep_TeamStats()
{
	// Team stats replicated
}
