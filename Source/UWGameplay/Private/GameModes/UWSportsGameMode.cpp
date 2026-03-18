// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWSportsGameMode.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Objects/UWBall.h"
#include "Objects/UWGoalVolume.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "UWGameplay.h"

AUWSportsGameMode::AUWSportsGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	// Sports are always team-based (2 teams by default)
	NumTeams = 2;

	// Initialize scores for 2 teams
	TeamScores.SetNum(2);
	TeamScores[0] = 0;
	TeamScores[1] = 0;
}

void AUWSportsGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Ensure TeamScores array is sized for NumTeams
	if (TeamScores.Num() < NumTeams)
	{
		TeamScores.SetNum(NumTeams);
		for (int32 i = 0; i < NumTeams; ++i)
		{
			TeamScores[i] = 0;
		}
	}

	BindGoalVolumes();
}

void AUWSportsGameMode::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (!HasAuthority() || !bMatchActive)
	{
		return;
	}

	// Don't count down during halftime — the halftime timer handles resumption
	if (bInHalftime)
	{
		return;
	}

	// Count down period timer
	if (PeriodTimeRemaining > 0.0f)
	{
		PeriodTimeRemaining -= DeltaTime;

		if (PeriodTimeRemaining <= 0.0f)
		{
			PeriodTimeRemaining = 0.0f;
			EndPeriod();
		}
	}
}

void AUWSportsGameMode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWSportsGameMode, CurrentPeriod);
	DOREPLIFETIME(AUWSportsGameMode, PeriodTimeRemaining);
	DOREPLIFETIME(AUWSportsGameMode, TeamScores);
	DOREPLIFETIME(AUWSportsGameMode, bInOvertime);
	DOREPLIFETIME(AUWSportsGameMode, bInHalftime);
}

void AUWSportsGameMode::StartMatch()
{
	Super::StartMatch();
	HandleMatchHasStarted();
}

void AUWSportsGameMode::HandleMatchHasStarted()
{
	UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Match started"));

	// Reset scores
	for (int32 i = 0; i < TeamScores.Num(); ++i)
	{
		TeamScores[i] = 0;
	}

	bInOvertime = false;
	bInHalftime = false;

	// Spawn the ball
	SpawnBall();

	// Start first period
	StartPeriod(1);
}

void AUWSportsGameMode::StartPeriod(int32 Period)
{
	CurrentPeriod = Period;
	PeriodTimeRemaining = bInOvertime ? OvertimeDuration : PeriodDuration;
	bMatchActive = true;
	bInHalftime = false;

	// Reset the field (ball to center, etc.)
	ResetField();

	OnPeriodStarted.Broadcast(CurrentPeriod);

	UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Period %d started (%.0f seconds)"),
		CurrentPeriod, PeriodTimeRemaining);
}

void AUWSportsGameMode::EndPeriod()
{
	bMatchActive = false;

	OnPeriodEnded.Broadcast(CurrentPeriod);

	UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Period %d ended"), CurrentPeriod);

	if (bInOvertime)
	{
		// Overtime ended without golden goal — check scores
		CheckMatchEnd();
		return;
	}

	// Check if there are more periods
	if (CurrentPeriod < PeriodsCount)
	{
		// Check if it's halftime (after the first half of periods)
		const int32 HalftimePeriod = PeriodsCount / 2;
		if (CurrentPeriod == HalftimePeriod && HalftimeBreak > 0.0f)
		{
			StartHalftime();
		}
		else
		{
			StartPeriod(CurrentPeriod + 1);
		}
	}
	else
	{
		// All periods complete — check if we need overtime
		CheckMatchEnd();
	}
}

void AUWSportsGameMode::StartHalftime()
{
	bInHalftime = true;

	OnHalftimeStarted.Broadcast();

	UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Halftime started (%.0f seconds)"), HalftimeBreak);

	// Schedule end of halftime
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			HalftimeTimerHandle,
			[this]()
			{
				bInHalftime = false;
				StartPeriod(CurrentPeriod + 1);
			},
			HalftimeBreak,
			false
		);
	}
}

void AUWSportsGameMode::StartOvertime()
{
	bInOvertime = true;

	OnOvertimeStarted.Broadcast();

	UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Overtime started (%.0f seconds, GoldenGoal: %s)"),
		OvertimeDuration, bGoldenGoal ? TEXT("Yes") : TEXT("No"));

	StartPeriod(PeriodsCount + 1);
}

void AUWSportsGameMode::OnGoalScored(int32 ScoringTeam, APawn* Scorer, int32 Points)
{
	if (!HasAuthority())
	{
		return;
	}

	// Validate scoring team (1-based to 0-based index)
	const int32 ScoreIndex = ScoringTeam - 1;
	if (ScoreIndex < 0 || ScoreIndex >= TeamScores.Num())
	{
		UE_LOG(LogUWGameplay, Warning, TEXT("SportsGameMode: Invalid scoring team %d"), ScoringTeam);
		return;
	}

	// Add points
	TeamScores[ScoreIndex] += Points;

	UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Team %d scored %d points (Total: %d). Scorer: %s"),
		ScoringTeam, Points, TeamScores[ScoreIndex],
		Scorer ? *Scorer->GetName() : TEXT("Unknown"));

	// Also update the game state team score
	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->AddTeamScore(ScoringTeam, Points);
	}

	// Fire event
	OnGoalScoredEvent.Broadcast(ScoringTeam, Scorer);

	// Golden goal check
	if (bInOvertime && bGoldenGoal)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Golden goal! Match over."));
		bMatchActive = false;

		const int32 Winner = GetWinningTeam();
		OnMatchEnded.Broadcast(Winner);
		EndMatch();
		return;
	}

	// Reset the field after goal
	ResetField();
}

void AUWSportsGameMode::ResetField()
{
	// Reset ball to spawn location
	if (ActiveBall)
	{
		ActiveBall->ResetToLocation(BallSpawnLocation);
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("SportsGameMode: Field reset"));
}

int32 AUWSportsGameMode::GetTeamScore(int32 InTeamIndex) const
{
	const int32 ArrayIndex = InTeamIndex - 1;
	if (ArrayIndex >= 0 && ArrayIndex < TeamScores.Num())
	{
		return TeamScores[ArrayIndex];
	}
	return 0;
}

int32 AUWSportsGameMode::GetWinningTeam() const
{
	if (TeamScores.Num() < 2)
	{
		return -1;
	}

	int32 BestTeam = -1;
	int32 BestScore = -1;
	bool bTied = false;

	for (int32 i = 0; i < TeamScores.Num(); ++i)
	{
		if (TeamScores[i] > BestScore)
		{
			BestScore = TeamScores[i];
			BestTeam = i + 1; // Convert to 1-based
			bTied = false;
		}
		else if (TeamScores[i] == BestScore)
		{
			bTied = true;
		}
	}

	return bTied ? -1 : BestTeam;
}

void AUWSportsGameMode::CheckMatchEnd()
{
	const int32 Winner = GetWinningTeam();

	if (Winner == -1)
	{
		// Tied — start overtime if enabled, otherwise end as draw
		if (bEnableOvertime && !bInOvertime)
		{
			StartOvertime();
			return;
		}

		// Draw
		UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Match ended in a draw"));
		OnMatchEnded.Broadcast(-1);
		EndMatch();
	}
	else
	{
		UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Match over! Team %d wins"), Winner);
		OnMatchEnded.Broadcast(Winner);
		EndMatch();
	}
}

void AUWSportsGameMode::SpawnBall()
{
	if (!HasAuthority())
	{
		return;
	}

	// Destroy existing ball
	if (ActiveBall)
	{
		ActiveBall->Destroy();
		ActiveBall = nullptr;
	}

	// Determine ball class
	TSubclassOf<AUWBall> SpawnClass = BallClass;
	if (!SpawnClass)
	{
		SpawnClass = AUWBall::StaticClass();
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	ActiveBall = GetWorld()->SpawnActor<AUWBall>(SpawnClass, BallSpawnLocation, FRotator::ZeroRotator, SpawnParams);

	if (ActiveBall)
	{
		UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Ball spawned at %s"), *BallSpawnLocation.ToString());
	}
	else
	{
		UE_LOG(LogUWGameplay, Error, TEXT("SportsGameMode: Failed to spawn ball!"));
	}
}

void AUWSportsGameMode::BindGoalVolumes()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	int32 BoundCount = 0;
	for (TActorIterator<AUWGoalVolume> It(World); It; ++It)
	{
		AUWGoalVolume* GoalVolume = *It;
		if (GoalVolume)
		{
			GoalVolume->OnGoalScored.AddDynamic(this, &AUWSportsGameMode::OnGoalScored);
			++BoundCount;
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("SportsGameMode: Bound to %d goal volumes"), BoundCount);
}
