// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWPlayerState.h"
#include "Net/UnrealNetwork.h"

AUWPlayerState::AUWPlayerState()
{
	bReplicates = true;
}

void AUWPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWPlayerState, TeamId);
	DOREPLIFETIME(AUWPlayerState, Stats);
}

void AUWPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);

	if (AUWPlayerState* UWPlayerState = Cast<AUWPlayerState>(PlayerState))
	{
		UWPlayerState->TeamId = TeamId;
		UWPlayerState->Stats = Stats;
	}
}

void AUWPlayerState::SetTeamId(EUWTeamId NewTeamId)
{
	if (TeamId != NewTeamId)
	{
		TeamId = NewTeamId;
		OnTeamChanged.Broadcast(this, NewTeamId);
	}
}

bool AUWPlayerState::IsSameTeam(const AUWPlayerState* Other) const
{
	if (!Other || !IsOnTeam())
	{
		return false;
	}
	return TeamId == Other->TeamId;
}

void AUWPlayerState::AddScore(int32 Amount)
{
	int32 OldScore = Stats.Score;
	Stats.Score += Amount;

	// Also update the built-in score
	SetScore(static_cast<float>(Stats.Score));

	OnScoreChanged.Broadcast(this, Stats.Score, Amount);
}

void AUWPlayerState::RecordKill(AUWPlayerState* Victim, bool bHeadshot)
{
	Stats.Kills++;
	Stats.CurrentStreak++;

	if (Stats.CurrentStreak > Stats.BestStreak)
	{
		Stats.BestStreak = Stats.CurrentStreak;
	}

	if (bHeadshot)
	{
		Stats.Headshots++;
	}

	// Check for teamkill
	if (Victim && IsSameTeam(Victim))
	{
		Stats.Teamkills++;
	}
}

void AUWPlayerState::RecordDeath(AUWPlayerState* Killer)
{
	Stats.Deaths++;
	Stats.CurrentStreak = 0;

	// Check for suicide
	if (!Killer || Killer == this)
	{
		Stats.Suicides++;
	}
}

void AUWPlayerState::RecordAssist(AUWPlayerState* Killer, AUWPlayerState* Victim)
{
	Stats.Assists++;
}

void AUWPlayerState::RecordDamage(float DamageDealt, float DamageReceived)
{
	Stats.DamageDealt += DamageDealt;
	Stats.DamageReceived += DamageReceived;
}

void AUWPlayerState::AddCustomStat(FGameplayTag StatTag, int32 Amount)
{
	if (int32* Value = Stats.CustomStats.Find(StatTag))
	{
		*Value += Amount;
	}
	else
	{
		Stats.CustomStats.Add(StatTag, Amount);
	}
}

void AUWPlayerState::ResetStats()
{
	Stats.Reset();
	SetScore(0.0f);
	OnScoreChanged.Broadcast(this, 0, -Stats.Score);
}

void AUWPlayerState::OnRep_TeamId()
{
	OnTeamChanged.Broadcast(this, TeamId);
}

void AUWPlayerState::OnRep_Stats()
{
	int32 Delta = Stats.Score - LastReplicatedScore;
	if (Delta != 0)
	{
		OnScoreChanged.Broadcast(this, Stats.Score, Delta);
		LastReplicatedScore = Stats.Score;
	}
}
