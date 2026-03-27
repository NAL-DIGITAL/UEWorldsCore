// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWRaceGameMode.h"
#include "UWGameplay.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Objects/UWCheckpoint.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"

AUWRaceGameMode::AUWRaceGameMode()
{
	NumTeams = 0; // Racing is typically FFA
	PrimaryActorTick.bCanEverTick = true;
	RespawnDelay = 0.0f; // Instant respawn at checkpoint
	MinPlayersToStart = 1; // Can race solo
}

void AUWRaceGameMode::BeginPlay()
{
	Super::BeginPlay();

	ResolveCheckpoints();
}

void AUWRaceGameMode::InitGameState()
{
	Super::InitGameState();

	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->MatchTimeLimit = 0.0f; // No global time limit for races
		UWGS->ScoreLimit = 0;
	}
}

void AUWRaceGameMode::StartMatch()
{
	Super::StartMatch();

	InitializePlayerRaceData();
	StartCountdown();
}

void AUWRaceGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (CountdownState == EUWRaceCountdownState::Racing)
	{
		UpdatePositions();

		// Check if all players have finished
		if (IsRaceComplete())
		{
			CountdownState = EUWRaceCountdownState::Finished;
			EndMatch();
		}
	}
}

void AUWRaceGameMode::OnPlayerDeath(AController* Player, AActor* Killer)
{
	if (!Player || CountdownState != EUWRaceCountdownState::Racing)
	{
		return;
	}

	// In race mode, death means respawn at last checkpoint
	TWeakObjectPtr<AController> WeakPlayer(Player);
	FUWPlayerRaceData* Data = PlayerRaceDataMap.Find(WeakPlayer);
	if (Data && !Data->bFinished)
	{
		// Short delay then respawn at checkpoint — weak pointer guards against disconnect
		FTimerHandle TempTimer;
		TWeakObjectPtr<AController> WeakPlayerForRespawn(Player);
		GetWorldTimerManager().SetTimer(TempTimer, [this, WeakPlayerForRespawn]()
		{
			if (AController* P = WeakPlayerForRespawn.Get())
			{
				RespawnAtLastCheckpoint(P);
			}
		}, 1.0f, false);
	}
}

// ========== State Queries ==========

FUWPlayerRaceData AUWRaceGameMode::GetPlayerRaceData(AController* Player) const
{
	if (!Player)
	{
		return FUWPlayerRaceData();
	}

	TWeakObjectPtr<AController> WeakPlayer(const_cast<AController*>(Player));
	const FUWPlayerRaceData* Data = PlayerRaceDataMap.Find(WeakPlayer);
	return Data ? *Data : FUWPlayerRaceData();
}

int32 AUWRaceGameMode::GetPlayerPosition(AController* Player) const
{
	if (!Player)
	{
		return 0;
	}

	// Build sorted list and find player's position
	TArray<TPair<TWeakObjectPtr<AController>, int64>> SortedPlayers;
	for (const TPair<TWeakObjectPtr<AController>, FUWPlayerRaceData>& Pair : PlayerRaceDataMap)
	{
		if (Pair.Key.IsValid())
		{
			SortedPlayers.Add(TPair<TWeakObjectPtr<AController>, int64>(Pair.Key, GetPlayerProgressKey(Pair.Value)));
		}
	}

	SortedPlayers.Sort([](const TPair<TWeakObjectPtr<AController>, int64>& A,
		const TPair<TWeakObjectPtr<AController>, int64>& B)
	{
		return A.Value > B.Value;
	});

	TWeakObjectPtr<AController> WeakPlayer(const_cast<AController*>(Player));
	for (int32 i = 0; i < SortedPlayers.Num(); ++i)
	{
		if (SortedPlayers[i].Key == WeakPlayer)
		{
			return i + 1;
		}
	}

	return 0;
}

int32 AUWRaceGameMode::GetTotalCheckpoints() const
{
	return ResolvedCheckpoints.Num();
}

TArray<AUWPlayerState*> AUWRaceGameMode::GetPlayersByPosition() const
{
	TArray<TPair<AUWPlayerState*, int64>> Sorted;

	for (const TPair<TWeakObjectPtr<AController>, FUWPlayerRaceData>& Pair : PlayerRaceDataMap)
	{
		AController* Controller = Pair.Key.Get();
		if (!Controller)
		{
			continue;
		}

		AUWPlayerState* PS = Cast<AUWPlayerState>(Controller->PlayerState);
		if (PS)
		{
			Sorted.Add(TPair<AUWPlayerState*, int64>(PS, GetPlayerProgressKey(Pair.Value)));
		}
	}

	Sorted.Sort([](const TPair<AUWPlayerState*, int64>& A, const TPair<AUWPlayerState*, int64>& B)
	{
		return A.Value > B.Value;
	});

	TArray<AUWPlayerState*> Result;
	for (const auto& Entry : Sorted)
	{
		Result.Add(Entry.Key);
	}
	return Result;
}

float AUWRaceGameMode::GetOverallBestLapTime() const
{
	float Best = 0.0f;
	for (const TPair<TWeakObjectPtr<AController>, FUWPlayerRaceData>& Pair : PlayerRaceDataMap)
	{
		if (Pair.Value.BestLapTime > 0.0f && (Best <= 0.0f || Pair.Value.BestLapTime < Best))
		{
			Best = Pair.Value.BestLapTime;
		}
	}
	return Best;
}

int32 AUWRaceGameMode::GetFinishedPlayerCount() const
{
	int32 Count = 0;
	for (const TPair<TWeakObjectPtr<AController>, FUWPlayerRaceData>& Pair : PlayerRaceDataMap)
	{
		if (Pair.Value.bFinished)
		{
			Count++;
		}
	}
	return Count;
}

bool AUWRaceGameMode::IsRaceComplete() const
{
	if (PlayerRaceDataMap.Num() == 0)
	{
		return false;
	}

	for (const TPair<TWeakObjectPtr<AController>, FUWPlayerRaceData>& Pair : PlayerRaceDataMap)
	{
		if (!Pair.Value.bFinished && Pair.Key.IsValid())
		{
			return false;
		}
	}
	return true;
}

// ========== Internal: Countdown ==========

void AUWRaceGameMode::StartCountdown()
{
	CountdownState = EUWRaceCountdownState::Counting;
	CurrentCountdownNumber = CountdownCount;

	K2_OnCountdownTick(CurrentCountdownNumber);

	GetWorldTimerManager().SetTimer(CountdownTimerHandle, this,
		&AUWRaceGameMode::OnCountdownTick, CountdownInterval, true);
}

void AUWRaceGameMode::OnCountdownTick()
{
	CurrentCountdownNumber--;

	if (CurrentCountdownNumber > 0)
	{
		K2_OnCountdownTick(CurrentCountdownNumber);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(CountdownTimerHandle);
		OnCountdownComplete();
	}
}

void AUWRaceGameMode::OnCountdownComplete()
{
	CountdownState = EUWRaceCountdownState::Racing;
	CurrentCountdownNumber = 0;
	RaceStartTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;

	// Initialize lap start times for all players
	for (TPair<TWeakObjectPtr<AController>, FUWPlayerRaceData>& Pair : PlayerRaceDataMap)
	{
		Pair.Value.CurrentLap = 1;
		Pair.Value.CurrentLapStartTime = RaceStartTime;
	}

	K2_OnCountdownTick(0); // 0 = GO!
	K2_OnRaceStarted();

	UE_LOG(LogUWGameplay, Log, TEXT("Race: GO!"));
}

// ========== Internal: Checkpoint Resolution ==========

void AUWRaceGameMode::ResolveCheckpoints()
{
	ResolvedCheckpoints.Empty();

	for (const TSoftObjectPtr<AUWCheckpoint>& SoftCheckpoint : Checkpoints)
	{
		AUWCheckpoint* CP = SoftCheckpoint.Get();
		if (CP)
		{
			ResolvedCheckpoints.Add(CP);

			// Bind to checkpoint's delegate
			CP->OnCheckpointReached.AddDynamic(this, &AUWRaceGameMode::OnCheckpointOverlap);
		}
		else
		{
			UE_LOG(LogUWGameplay, Warning, TEXT("Race: Failed to resolve checkpoint at index %d"), ResolvedCheckpoints.Num());
			ResolvedCheckpoints.Add(nullptr);
		}
	}

	UE_LOG(LogUWGameplay, Log, TEXT("Race: Resolved %d checkpoints"), ResolvedCheckpoints.Num());
}

void AUWRaceGameMode::InitializePlayerRaceData()
{
	PlayerRaceDataMap.Empty();
	PreviousPositions.Empty();
	NextFinishPosition = 1;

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
			FUWPlayerRaceData Data;
			Data.CurrentLap = 0;
			Data.CurrentCheckpoint = -1;
			PlayerRaceDataMap.Add(WeakPC, Data);
		}
	}
}

// ========== Internal: Checkpoint Handling ==========

void AUWRaceGameMode::OnCheckpointOverlap(AUWCheckpoint* Checkpoint, AActor* Actor, int32 CheckpointIndex)
{
	if (CountdownState != EUWRaceCountdownState::Racing || !Actor)
	{
		return;
	}

	APawn* Pawn = Cast<APawn>(Actor);
	if (!Pawn)
	{
		return;
	}

	AController* Controller = Pawn->GetController();
	if (!Controller)
	{
		return;
	}

	// Find the checkpoint's index in our ordered list (not the checkpoint's own index)
	int32 OrderedIndex = -1;
	for (int32 i = 0; i < ResolvedCheckpoints.Num(); ++i)
	{
		if (ResolvedCheckpoints[i].Get() == Checkpoint)
		{
			OrderedIndex = i;
			break;
		}
	}

	if (OrderedIndex >= 0)
	{
		HandleCheckpointReached(Controller, OrderedIndex);
	}
}

void AUWRaceGameMode::HandleCheckpointReached(AController* Player, int32 CheckpointIndex)
{
	TWeakObjectPtr<AController> WeakPlayer(Player);
	FUWPlayerRaceData* Data = PlayerRaceDataMap.Find(WeakPlayer);
	if (!Data || Data->bFinished)
	{
		return;
	}

	int32 NumCheckpoints = ResolvedCheckpoints.Num();
	if (NumCheckpoints == 0)
	{
		return;
	}

	// Must hit checkpoints in order. The expected next checkpoint:
	int32 ExpectedCheckpoint = (Data->CurrentCheckpoint + 1) % NumCheckpoints;

	if (CheckpointIndex != ExpectedCheckpoint)
	{
		// Wrong checkpoint order, ignore
		return;
	}

	Data->CurrentCheckpoint = CheckpointIndex;
	Data->CheckpointsHitThisLap++;

	AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState);

	// Award checkpoint points
	if (PS)
	{
		PS->AddScore(CheckpointPoints);
	}

	OnCheckpointReached.Broadcast(PS, CheckpointIndex, NumCheckpoints);

	UE_LOG(LogUWGameplay, Verbose, TEXT("Race: %s reached checkpoint %d/%d (lap %d)"),
		PS ? *PS->GetPlayerName() : TEXT("Unknown"), CheckpointIndex + 1, NumCheckpoints, Data->CurrentLap);

	// Check if this is the start/finish line and we've hit all checkpoints this lap
	bool bIsStartFinish = false;
	AUWCheckpoint* CP = ResolvedCheckpoints.IsValidIndex(CheckpointIndex) ? ResolvedCheckpoints[CheckpointIndex].Get() : nullptr;
	if (CP)
	{
		bIsStartFinish = CP->IsStartFinishLine();
	}

	// Lap completion: player reached the start/finish checkpoint after visiting all others
	if (bIsStartFinish && Data->CheckpointsHitThisLap >= NumCheckpoints)
	{
		HandleLapCompleted(Player);
	}
}

void AUWRaceGameMode::HandleLapCompleted(AController* Player)
{
	TWeakObjectPtr<AController> WeakPlayer(Player);
	FUWPlayerRaceData* Data = PlayerRaceDataMap.Find(WeakPlayer);
	if (!Data || Data->bFinished)
	{
		return;
	}

	UWorld* World = GetWorld();
	float CurrentTime = World ? World->GetTimeSeconds() : 0.0f;
	float LapTime = CurrentTime - Data->CurrentLapStartTime;

	// Record lap time
	Data->LapTimes.Add(LapTime);
	if (Data->BestLapTime <= 0.0f || LapTime < Data->BestLapTime)
	{
		Data->BestLapTime = LapTime;
	}

	AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState);

	// Award lap points
	if (PS)
	{
		PS->AddScore(LapPoints);
	}

	OnLapCompleted.Broadcast(PS, Data->CurrentLap, LapTime);

	UE_LOG(LogUWGameplay, Log, TEXT("Race: %s completed lap %d in %.2fs"),
		PS ? *PS->GetPlayerName() : TEXT("Unknown"), Data->CurrentLap, LapTime);

	// Check if race is finished for this player
	if (Data->CurrentLap >= TotalLaps)
	{
		HandlePlayerFinished(Player);
		return;
	}

	// Start next lap
	Data->CurrentLap++;
	Data->CurrentLapStartTime = CurrentTime;
	Data->CheckpointsHitThisLap = 0;
	// Note: CurrentCheckpoint stays at the start/finish so the next expected
	// checkpoint will be index 0 + 1 = 1 (first checkpoint after start/finish)
	// unless start/finish is the last checkpoint, in which case next is 0.
}

void AUWRaceGameMode::HandlePlayerFinished(AController* Player)
{
	TWeakObjectPtr<AController> WeakPlayer(Player);
	FUWPlayerRaceData* Data = PlayerRaceDataMap.Find(WeakPlayer);
	if (!Data || Data->bFinished)
	{
		return;
	}

	UWorld* World = GetWorld();
	float CurrentTime = World ? World->GetTimeSeconds() : 0.0f;

	Data->bFinished = true;
	Data->FinishPosition = NextFinishPosition++;
	Data->TotalRaceTime = CurrentTime - RaceStartTime;

	AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState);

	// Award finish points (decreased per position)
	int32 Points = FMath::Max(0, FinishBasePoints - (Data->FinishPosition - 1) * FinishPointsReductionPerPlace);
	if (PS)
	{
		PS->AddScore(Points);
	}

	OnRaceFinished.Broadcast(PS, Data->FinishPosition, Data->TotalRaceTime);
	K2_OnPlayerFinished(PS, Data->FinishPosition);

	UE_LOG(LogUWGameplay, Log, TEXT("Race: %s finished in position %d! Time: %.2fs"),
		PS ? *PS->GetPlayerName() : TEXT("Unknown"), Data->FinishPosition, Data->TotalRaceTime);
}

// ========== Internal: Respawn ==========

void AUWRaceGameMode::RespawnAtLastCheckpoint(AController* Player)
{
	if (!Player)
	{
		return;
	}

	TWeakObjectPtr<AController> WeakPlayer(Player);
	FUWPlayerRaceData* Data = PlayerRaceDataMap.Find(WeakPlayer);
	if (!Data)
	{
		// Fallback to default respawn
		RespawnPlayer(Player);
		return;
	}

	// Find the checkpoint to respawn at
	int32 RespawnCheckpointIndex = Data->CurrentCheckpoint;
	if (RespawnCheckpointIndex < 0)
	{
		// Haven't reached any checkpoint yet, respawn at start
		RespawnCheckpointIndex = 0;
	}

	FTransform SpawnTransform = GetCheckpointTransform(RespawnCheckpointIndex);

	// Destroy current pawn and respawn
	if (APawn* OldPawn = Player->GetPawn())
	{
		OldPawn->Destroy();
	}

	// Use RestartPlayerAtTransform if available, otherwise manual spawn
	APawn* NewPawn = GetWorld()->SpawnActor<APawn>(
		DefaultPawnClass,
		SpawnTransform.GetLocation(),
		SpawnTransform.GetRotation().Rotator()
	);

	if (NewPawn)
	{
		Player->Possess(NewPawn);
	}

	UE_LOG(LogUWGameplay, Verbose, TEXT("Race: Respawned %s at checkpoint %d"),
		*Player->GetName(), RespawnCheckpointIndex);
}

// ========== Internal: Position Tracking ==========

void AUWRaceGameMode::UpdatePositions()
{
	// Build sorted player list by progress
	TArray<TPair<TWeakObjectPtr<AController>, int64>> SortedPlayers;
	for (const TPair<TWeakObjectPtr<AController>, FUWPlayerRaceData>& Pair : PlayerRaceDataMap)
	{
		if (Pair.Key.IsValid())
		{
			SortedPlayers.Add(TPair<TWeakObjectPtr<AController>, int64>(Pair.Key, GetPlayerProgressKey(Pair.Value)));
		}
	}

	SortedPlayers.Sort([](const TPair<TWeakObjectPtr<AController>, int64>& A,
		const TPair<TWeakObjectPtr<AController>, int64>& B)
	{
		return A.Value > B.Value;
	});

	// Assign positions and check for changes
	for (int32 i = 0; i < SortedPlayers.Num(); ++i)
	{
		int32 NewPosition = i + 1;
		TWeakObjectPtr<AController> WeakController = SortedPlayers[i].Key;

		int32* PrevPos = PreviousPositions.Find(WeakController);
		int32 OldPosition = PrevPos ? *PrevPos : NewPosition;

		if (OldPosition != NewPosition)
		{
			PreviousPositions.FindOrAdd(WeakController) = NewPosition;

			AController* Controller = WeakController.Get();
			if (Controller)
			{
				AUWPlayerState* PS = Cast<AUWPlayerState>(Controller->PlayerState);
				if (PS)
				{
					OnPositionChanged.Broadcast(PS, OldPosition, NewPosition);
				}
			}
		}
		else if (!PrevPos)
		{
			PreviousPositions.Add(WeakController, NewPosition);
		}
	}
}

int64 AUWRaceGameMode::GetPlayerProgressKey(const FUWPlayerRaceData& Data) const
{
	// Finished players are always ahead. Among finished, lower position is better (1st > 2nd).
	// Among racing players, higher lap and checkpoint is better.
	if (Data.bFinished)
	{
		// Finished: use large number minus position so 1st place > 2nd place
		return static_cast<int64>(1000000) - Data.FinishPosition;
	}

	// Racing: Lap * 10000 + Checkpoint * 100 + CheckpointsHitThisLap
	int32 NumCheckpoints = ResolvedCheckpoints.Num();
	return static_cast<int64>(Data.CurrentLap) * 10000
		+ static_cast<int64>(Data.CheckpointsHitThisLap) * 100
		+ static_cast<int64>(Data.CurrentCheckpoint + 1);
}

FTransform AUWRaceGameMode::GetCheckpointTransform(int32 Index) const
{
	if (ResolvedCheckpoints.IsValidIndex(Index))
	{
		AUWCheckpoint* CP = ResolvedCheckpoints[Index].Get();
		if (CP)
		{
			return CP->GetRespawnTransform();
		}
	}

	// Fallback: origin
	return FTransform::Identity;
}
