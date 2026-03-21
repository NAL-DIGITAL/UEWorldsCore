// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWDeathmatchGameMode.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"

AUWDeathmatchGameMode::AUWDeathmatchGameMode()
{
	// FFA by default
	NumTeams = 0;
}

void AUWDeathmatchGameMode::BeginPlay()
{
	// Set team count based on deathmatch type
	if (DeathmatchType == EUWDeathmatchType::Team)
	{
		NumTeams = 2;
	}
	else
	{
		NumTeams = 0;
	}

	Super::BeginPlay();
}

void AUWDeathmatchGameMode::InitGameState()
{
	Super::InitGameState();

	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->MatchTimeLimit = TimeLimit;
		UWGS->ScoreLimit = KillLimit;
	}
}

void AUWDeathmatchGameMode::OnGameEvent(const FUWScoreEventData& Event)
{
	// Extract killer/victim from event data
	AUWPlayerState* KillerPS = Cast<AUWPlayerState>(Event.Instigator);
	AUWPlayerState* VictimPS = Cast<AUWPlayerState>(Event.Victim);
	AController* Killer = KillerPS ? Cast<AController>(KillerPS->GetOwner()) : nullptr;

	int32 VictimStreak = VictimPS ? VictimPS->GetCurrentStreak() : 0;

	// Call parent (updates stats and scores)
	Super::OnGameEvent(Event);

	// Only process kill events
	if (!Event.EventType.MatchesTag(UWTags::Score_Kill))
	{
		return;
	}

	// Track multi-kills
	if (Killer && KillerPS != VictimPS && bEnableMultiKills)
	{
		TrackMultiKill(Killer);
	}

	// Check for streak events
	CheckStreakAnnouncement(KillerPS, VictimPS);

	// Check if streak was ended
	if (VictimStreak >= 5 && KillerPS && VictimPS && KillerPS != VictimPS)
	{
		OnStreakEnded.Broadcast(VictimPS, KillerPS, VictimStreak);
	}
}

void AUWDeathmatchGameMode::TrackMultiKill(AController* Killer)
{
	if (!Killer)
	{
		return;
	}

	float CurrentTime = GetWorld()->GetTimeSeconds();

	TPair<float, int32>* TrackedKills = MultiKillTracker.Find(Killer);
	if (TrackedKills)
	{
		// Check if within time window
		if (CurrentTime - TrackedKills->Key <= MultiKillWindow)
		{
			TrackedKills->Value++;
			TrackedKills->Key = CurrentTime;

			// Broadcast multi-kill
			if (AUWPlayerState* KillerPS = Cast<AUWPlayerState>(Killer->PlayerState))
			{
				OnMultiKill.Broadcast(KillerPS, TrackedKills->Value);

				// Award bonus points
				if (AUWGameStateBase* UWGS = GetUWGameState())
				{
					int32 Bonus = UWGS->ScoreConfig.MultiKillBonus * TrackedKills->Value;
					KillerPS->AddScore(Bonus);
				}
			}
		}
		else
		{
			// Reset counter
			TrackedKills->Key = CurrentTime;
			TrackedKills->Value = 1;
		}
	}
	else
	{
		// First kill tracked
		MultiKillTracker.Add(Killer, TPair<float, int32>(CurrentTime, 1));
	}
}

void AUWDeathmatchGameMode::CheckStreakAnnouncement(AUWPlayerState* Killer, AUWPlayerState* Victim)
{
	if (!Killer || Killer == Cast<AUWPlayerState>(Victim))
	{
		return;
	}

	int32 Streak = Killer->GetCurrentStreak();

	// Announce at specific streak counts
	static const TArray<int32> StreakAnnouncements = { 5, 10, 15, 20, 25, 30 };
	if (StreakAnnouncements.Contains(Streak))
	{
		OnKillStreak.Broadcast(Killer, Streak);
	}
}
