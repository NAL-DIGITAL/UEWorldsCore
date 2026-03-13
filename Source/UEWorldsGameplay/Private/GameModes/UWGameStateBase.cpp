// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Net/UnrealNetwork.h"

AUWGameStateBase::AUWGameStateBase()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = true;
}

void AUWGameStateBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWGameStateBase, bTeamGame);
	DOREPLIFETIME(AUWGameStateBase, NumTeams);
	DOREPLIFETIME(AUWGameStateBase, MatchState);
	DOREPLIFETIME(AUWGameStateBase, TeamStats);
	DOREPLIFETIME(AUWGameStateBase, MatchStartTime);
	DOREPLIFETIME(AUWGameStateBase, MatchTimeLimit);
	DOREPLIFETIME(AUWGameStateBase, ScoreLimit);
	DOREPLIFETIME(AUWGameStateBase, bFirstBloodOccurred);
}

void AUWGameStateBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (HasAuthority() && MatchState == EUWMatchState::InProgress)
	{
		CheckWinConditions();
	}
}

void AUWGameStateBase::SetMatchState(EUWMatchState NewState)
{
	if (MatchState != NewState)
	{
		MatchState = NewState;

		if (NewState == EUWMatchState::InProgress)
		{
			MatchStartTime = GetServerWorldTimeSeconds();
		}

		OnMatchStateChanged.Broadcast(NewState);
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
		NewTeam.TeamId = static_cast<EUWTeamId>(i);
		TeamStats.Add(NewTeam);
	}
}

FUWTeamStats AUWGameStateBase::GetTeamStats(EUWTeamId TeamId) const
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

int32 AUWGameStateBase::GetTeamScore(EUWTeamId TeamId) const
{
	return GetTeamStats(TeamId).Score;
}

void AUWGameStateBase::AddTeamScore(EUWTeamId TeamId, int32 Amount)
{
	for (FUWTeamStats& Team : TeamStats)
	{
		if (Team.TeamId == TeamId)
		{
			Team.Score += Amount;
			OnTeamScoreChanged.Broadcast(TeamId, Team.Score, Amount);
			return;
		}
	}
}

TArray<AUWPlayerState*> AUWGameStateBase::GetPlayersOnTeam(EUWTeamId TeamId) const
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

int32 AUWGameStateBase::GetPlayerCountOnTeam(EUWTeamId TeamId) const
{
	return GetPlayersOnTeam(TeamId).Num();
}

EUWTeamId AUWGameStateBase::GetLeadingTeam() const
{
	EUWTeamId BestTeam = EUWTeamId::None;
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

		// Update team score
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
}

void AUWGameStateBase::NotifyFirstBlood(AUWPlayerState* Killer)
{
	if (bFirstBloodOccurred || !Killer)
	{
		return;
	}

	bFirstBloodOccurred = true;
	Killer->AddScore(ScoreConfig.FirstBloodBonus);
	OnFirstBlood.Broadcast(Killer);
}

void AUWGameStateBase::CheckWinConditions()
{
	// Check time limit
	if (MatchTimeLimit > 0.0f && GetRemainingMatchTime() <= 0.0f)
	{
		SetMatchState(EUWMatchState::PostMatch);
		return;
	}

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
