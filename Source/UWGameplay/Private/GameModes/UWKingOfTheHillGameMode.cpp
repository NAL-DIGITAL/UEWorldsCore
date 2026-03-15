// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWKingOfTheHillGameMode.h"
#include "UWGameplay.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Primitives/UWZone.h"
#include "Core/UWGameplayTags.h"
#include "GameFramework/PlayerController.h"

AUWKingOfTheHillGameMode::AUWKingOfTheHillGameMode()
{
	NumTeams = 2;
	PrimaryActorTick.bCanEverTick = true;
}

void AUWKingOfTheHillGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Initialize capture progress for each team
	CaptureProgressMap.Empty();
	for (int32 i = 1; i <= NumTeams; ++i)
	{
		CaptureProgressMap.Add(i, 0.0f);
	}

	HillState = EUWHillState::Neutral;
	ControllingTeamId = 0;
	ScoreTickAccumulator = 0.0f;
}

void AUWKingOfTheHillGameMode::InitGameState()
{
	Super::InitGameState();

	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->MatchTimeLimit = TimeLimit;
		UWGS->ScoreLimit = ScoreLimitToWin;
	}
}

void AUWKingOfTheHillGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS || !UWGS->IsMatchInProgress())
	{
		return;
	}

	TickCapture(DeltaSeconds);
	TickScoring(DeltaSeconds);
	CheckKotHWinConditions();
}

void AUWKingOfTheHillGameMode::OnGameEvent(const FUWScoreEventData& Event)
{
	// Handle objective capture events
	if (Event.EventType.MatchesTag(UWTags::Score_ObjectiveCapture))
	{
		// KotH handles capture internally via tick
		return;
	}

	Super::OnGameEvent(Event);
}

// ========== State Queries ==========

float AUWKingOfTheHillGameMode::GetCaptureProgress(int32 TeamId) const
{
	const float* Progress = CaptureProgressMap.Find(TeamId);
	return Progress ? *Progress : 0.0f;
}

float AUWKingOfTheHillGameMode::GetCaptureProgressPercent(int32 TeamId) const
{
	if (MaxCaptureProgress <= 0.0f)
	{
		return 0.0f;
	}
	return FMath::Clamp(GetCaptureProgress(TeamId) / MaxCaptureProgress, 0.0f, 1.0f);
}

int32 AUWKingOfTheHillGameMode::GetTeamPlayersInZone(int32 TeamId) const
{
	TMap<int32, int32> TeamCounts = CountTeamsInZone();
	const int32* Count = TeamCounts.Find(TeamId);
	return Count ? *Count : 0;
}

// ========== Internal ==========

TMap<int32, int32> AUWKingOfTheHillGameMode::CountTeamsInZone() const
{
	TMap<int32, int32> TeamCounts;

	// Initialize counts for all teams
	for (int32 i = 1; i <= NumTeams; ++i)
	{
		TeamCounts.Add(i, 0);
	}

	if (!HillZone)
	{
		return TeamCounts;
	}

	TArray<AActor*> ActorsInZone = HillZone->GetActorsInZone();
	for (AActor* Actor : ActorsInZone)
	{
		APawn* Pawn = Cast<APawn>(Actor);
		if (!Pawn)
		{
			continue;
		}

		AController* Controller = Pawn->GetController();
		if (!Controller)
		{
			continue;
		}

		AUWPlayerState* PS = Cast<AUWPlayerState>(Controller->PlayerState);
		if (!PS || !PS->IsOnTeam())
		{
			continue;
		}

		int32 TeamId = PS->GetTeamId();
		if (int32* Count = TeamCounts.Find(TeamId))
		{
			(*Count)++;
		}
	}

	return TeamCounts;
}

void AUWKingOfTheHillGameMode::TickCapture(float DeltaSeconds)
{
	if (!HillZone)
	{
		return;
	}

	TMap<int32, int32> TeamCounts = CountTeamsInZone();

	// Determine which teams are present
	TArray<int32> PresentTeams;
	for (const TPair<int32, int32>& Pair : TeamCounts)
	{
		if (Pair.Value > 0)
		{
			PresentTeams.Add(Pair.Key);
		}
	}

	int32 NumTeamsPresent = PresentTeams.Num();

	// No one on the hill
	if (NumTeamsPresent == 0)
	{
		// Decay capture progress for non-controlling teams
		for (TPair<int32, float>& Pair : CaptureProgressMap)
		{
			if (Pair.Key != ControllingTeamId && Pair.Value > 0.0f)
			{
				Pair.Value = FMath::Max(0.0f, Pair.Value - CaptureDecaySpeed * DeltaSeconds);
			}
		}

		// If hill was being captured (not fully captured), decay back
		if (HillState == EUWHillState::Capturing)
		{
			// Find which team was capturing
			for (TPair<int32, float>& Pair : CaptureProgressMap)
			{
				if (Pair.Key != ControllingTeamId && Pair.Value > 0.0f)
				{
					Pair.Value = FMath::Max(0.0f, Pair.Value - CaptureDecaySpeed * DeltaSeconds);
					if (Pair.Value <= 0.0f)
					{
						if (ControllingTeamId != 0)
						{
							SetHillState(EUWHillState::Captured, ControllingTeamId);
						}
						else
						{
							SetHillState(EUWHillState::Neutral);
						}
					}
				}
			}
		}
		return;
	}

	// Multiple teams present = contested
	if (NumTeamsPresent > 1)
	{
		if (HillState != EUWHillState::Contested)
		{
			SetHillState(EUWHillState::Contested, NumTeamsPresent);
		}
		// No capture progress when contested
		return;
	}

	// Exactly one team on the hill
	int32 AttackingTeam = PresentTeams[0];
	int32 AttackerCount = TeamCounts[AttackingTeam];

	if (AttackingTeam == ControllingTeamId)
	{
		// Controlling team is on their own hill, maintain control
		if (HillState != EUWHillState::Captured)
		{
			SetHillState(EUWHillState::Captured, ControllingTeamId);
		}
		return;
	}

	// Attacking team is trying to capture
	// First, neutralize existing control
	if (ControllingTeamId != 0)
	{
		float* OwnerProgress = CaptureProgressMap.Find(ControllingTeamId);
		if (OwnerProgress && *OwnerProgress > 0.0f)
		{
			float CaptureSpeed = BaseCaptureSpeed + CaptureSpeedPerPlayer * FMath::Max(0, AttackerCount - 1);
			*OwnerProgress = FMath::Max(0.0f, *OwnerProgress - CaptureSpeed * DeltaSeconds);

			if (*OwnerProgress <= 0.0f)
			{
				// Hill neutralized
				int32 PreviousOwner = ControllingTeamId;
				ControllingTeamId = 0;
				SetHillState(EUWHillState::Neutral);
				OnHillNeutralized.Broadcast(PreviousOwner);
				K2_OnHillNeutralized(PreviousOwner);
			}
			else
			{
				if (HillState != EUWHillState::Capturing)
				{
					SetHillState(EUWHillState::Capturing, AttackingTeam);
				}
			}
			return;
		}
	}

	// No existing owner or owner neutralized -- build capture progress
	float* AttackerProgress = CaptureProgressMap.Find(AttackingTeam);
	if (!AttackerProgress)
	{
		return;
	}

	float CaptureSpeed = BaseCaptureSpeed + CaptureSpeedPerPlayer * FMath::Max(0, AttackerCount - 1);
	*AttackerProgress = FMath::Min(MaxCaptureProgress, *AttackerProgress + CaptureSpeed * DeltaSeconds);

	if (*AttackerProgress >= MaxCaptureProgress)
	{
		// Hill captured!
		ControllingTeamId = AttackingTeam;
		*AttackerProgress = MaxCaptureProgress;
		SetHillState(EUWHillState::Captured, AttackingTeam);

		float CaptureTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		OnHillCaptured.Broadcast(AttackingTeam, CaptureTime);
		K2_OnHillCaptured(AttackingTeam);

		// Fire a game event
		FUWScoreEventData Event;
		Event.EventType = UWTags::Score_ObjectiveCapture;
		Event.Timestamp = CaptureTime;

		UE_LOG(LogUWGameplay, Log, TEXT("KotH: Team %d captured the hill!"), AttackingTeam);
	}
	else
	{
		if (HillState != EUWHillState::Capturing)
		{
			SetHillState(EUWHillState::Capturing, AttackingTeam);
		}
	}
}

void AUWKingOfTheHillGameMode::TickScoring(float DeltaSeconds)
{
	if (ControllingTeamId == 0 || HillState != EUWHillState::Captured)
	{
		ScoreTickAccumulator = 0.0f;
		return;
	}

	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS)
	{
		return;
	}

	ScoreTickAccumulator += DeltaSeconds;

	// Award points every full second
	while (ScoreTickAccumulator >= 1.0f)
	{
		UWGS->AddTeamScore(ControllingTeamId, PointsPerSecond);
		ScoreTickAccumulator -= 1.0f;
	}
}

void AUWKingOfTheHillGameMode::CheckKotHWinConditions()
{
	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS)
	{
		return;
	}

	if (ScoreLimitToWin > 0)
	{
		for (int32 TeamIdx = 1; TeamIdx <= NumTeams; ++TeamIdx)
		{
			if (UWGS->GetTeamScore(TeamIdx) >= ScoreLimitToWin)
			{
				EndMatch();
				return;
			}
		}
	}
}

void AUWKingOfTheHillGameMode::SetHillState(EUWHillState NewState, int32 RelevantTeamId)
{
	if (HillState == NewState)
	{
		return;
	}

	EUWHillState OldState = HillState;
	HillState = NewState;

	switch (NewState)
	{
	case EUWHillState::Contested:
		OnHillContested.Broadcast(RelevantTeamId);
		K2_OnHillContested(RelevantTeamId);
		break;

	case EUWHillState::Neutral:
		// Neutralized event is broadcast separately with the previous owner
		break;

	case EUWHillState::Captured:
		// Captured event is broadcast separately with capture time
		break;

	case EUWHillState::Capturing:
		// No specific delegate for entering capturing state
		break;
	}
}
