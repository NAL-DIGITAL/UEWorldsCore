// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWCaptureTheFlagGameMode.h"
#include "UWGameplay.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Core/UWGameplayTags.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"

AUWCaptureTheFlagGameMode::AUWCaptureTheFlagGameMode()
{
	NumTeams = 2;
	PrimaryActorTick.bCanEverTick = true;
}

void AUWCaptureTheFlagGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Initialize flag data for both teams
	FlagDataArray.Empty();

	FUWFlagData Team1Flag;
	Team1Flag.OwningTeamId = UWTeam::Team1;
	Team1Flag.State = EUWFlagState::AtBase;
	FlagDataArray.Add(Team1Flag);

	FUWFlagData Team2Flag;
	Team2Flag.OwningTeamId = UWTeam::Team2;
	Team2Flag.State = EUWFlagState::AtBase;
	FlagDataArray.Add(Team2Flag);
}

void AUWCaptureTheFlagGameMode::InitGameState()
{
	Super::InitGameState();

	if (AUWGameStateBase* UWGS = GetUWGameState())
	{
		UWGS->MatchTimeLimit = TimeLimit;
		UWGS->ScoreLimit = CaptureLimit;
	}
}

void AUWCaptureTheFlagGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS || !UWGS->IsMatchInProgress())
	{
		return;
	}

	TickFlagProximity();
	TickAutoReturn(DeltaSeconds);
	CheckCTFWinConditions();
}

// ========== State Queries ==========

FUWFlagData AUWCaptureTheFlagGameMode::GetFlagData(int32 TeamId) const
{
	for (const FUWFlagData& Data : FlagDataArray)
	{
		if (Data.OwningTeamId == TeamId)
		{
			return Data;
		}
	}
	return FUWFlagData();
}

EUWFlagState AUWCaptureTheFlagGameMode::GetFlagState(int32 TeamId) const
{
	return GetFlagData(TeamId).State;
}

AController* AUWCaptureTheFlagGameMode::GetFlagCarrier(int32 TeamId) const
{
	const FUWFlagData Data = GetFlagData(TeamId);
	return Data.Carrier.Get();
}

bool AUWCaptureTheFlagGameMode::IsCarryingFlag(AController* Player) const
{
	if (!Player)
	{
		return false;
	}

	for (const FUWFlagData& Data : FlagDataArray)
	{
		if (Data.State == EUWFlagState::Carried && Data.Carrier.Get() == Player)
		{
			return true;
		}
	}
	return false;
}

int32 AUWCaptureTheFlagGameMode::GetCarriedFlagTeam(AController* Player) const
{
	if (!Player)
	{
		return 0;
	}

	for (const FUWFlagData& Data : FlagDataArray)
	{
		if (Data.State == EUWFlagState::Carried && Data.Carrier.Get() == Player)
		{
			return Data.OwningTeamId;
		}
	}
	return 0;
}

// ========== Flag Actions ==========

bool AUWCaptureTheFlagGameMode::TryPickupFlag(AController* Player, int32 FlagTeamId)
{
	if (!Player)
	{
		return false;
	}

	AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState);
	if (!PS)
	{
		return false;
	}

	FUWFlagData* FlagData = GetMutableFlagData(FlagTeamId);
	if (!FlagData)
	{
		return false;
	}

	// Can only pick up a flag that is at base or dropped
	if (FlagData->State == EUWFlagState::Carried)
	{
		return false;
	}

	// Cannot pick up your own team's flag (unless returning it - handled separately)
	if (PS->GetTeamId() == FlagTeamId)
	{
		// If the flag is dropped, touching it returns it
		if (FlagData->State == EUWFlagState::Dropped)
		{
			ReturnFlag(FlagTeamId, Player);
		}
		return false;
	}

	// Cannot carry two flags
	if (IsCarryingFlag(Player))
	{
		return false;
	}

	// Pick up the flag
	FVector PickupLoc = FlagData->State == EUWFlagState::Dropped ? FlagData->DroppedLocation : GetFlagBaseLocation(FlagTeamId);

	FlagData->State = EUWFlagState::Carried;
	FlagData->Carrier = Player;
	FlagData->AutoReturnTimer = 0.0f;

	OnFlagPickedUp.Broadcast(FlagTeamId, PS, PickupLoc);
	K2_OnFlagPickedUp(FlagTeamId, PS);

	UE_LOG(LogUWGameplay, Log, TEXT("CTF: %s picked up Team %d flag"), *PS->GetPlayerName(), FlagTeamId);

	return true;
}

void AUWCaptureTheFlagGameMode::DropFlag(AController* Player)
{
	if (!Player)
	{
		return;
	}

	for (FUWFlagData& Data : FlagDataArray)
	{
		if (Data.State == EUWFlagState::Carried && Data.Carrier.Get() == Player)
		{
			AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState);

			// Get the drop location from the player's pawn
			FVector DropLoc = FVector::ZeroVector;
			if (APawn* Pawn = Player->GetPawn())
			{
				DropLoc = Pawn->GetActorLocation();
			}

			Data.State = EUWFlagState::Dropped;
			Data.Carrier.Reset();
			Data.DroppedLocation = DropLoc;
			Data.AutoReturnTimer = FlagAutoReturnTime;

			OnFlagDropped.Broadcast(Data.OwningTeamId, PS, DropLoc);

			UE_LOG(LogUWGameplay, Log, TEXT("CTF: Team %d flag dropped at %s"),
				Data.OwningTeamId, *DropLoc.ToString());

			return;
		}
	}
}

void AUWCaptureTheFlagGameMode::ReturnFlag(int32 FlagTeamId, AController* Returner)
{
	FUWFlagData* FlagData = GetMutableFlagData(FlagTeamId);
	if (!FlagData || FlagData->State == EUWFlagState::AtBase)
	{
		return;
	}

	AUWPlayerState* ReturnerPS = Returner ? Cast<AUWPlayerState>(Returner->PlayerState) : nullptr;

	FlagData->State = EUWFlagState::AtBase;
	FlagData->Carrier.Reset();
	FlagData->DroppedLocation = FVector::ZeroVector;
	FlagData->AutoReturnTimer = 0.0f;

	OnFlagReturned.Broadcast(FlagTeamId, ReturnerPS);

	// Award return points to the player
	if (ReturnerPS)
	{
		ReturnerPS->AddScore(FlagReturnPoints);

		// Fire a game event for the flag return
		FUWScoreEventData Event;
		Event.EventType = UWTags::Score_FlagReturn;
		Event.Points = FlagReturnPoints;
		Event.Instigator = ReturnerPS;
		Event.Timestamp = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
		OnGameEvent(Event);
	}

	UE_LOG(LogUWGameplay, Log, TEXT("CTF: Team %d flag returned%s"),
		FlagTeamId,
		ReturnerPS ? *FString::Printf(TEXT(" by %s"), *ReturnerPS->GetPlayerName()) : TEXT(" (auto)"));
}

// ========== Overrides ==========

void AUWCaptureTheFlagGameMode::OnPlayerDeath(AController* Player, AActor* Killer)
{
	if (Player && IsCarryingFlag(Player))
	{
		// Check if killer gets bonus points for killing flag carrier
		if (Killer)
		{
			AController* KillerController = nullptr;
			if (APawn* KillerPawn = Cast<APawn>(Killer))
			{
				KillerController = KillerPawn->GetController();
			}
			else if (AController* AsController = Cast<AController>(Killer))
			{
				KillerController = AsController;
			}

			if (KillerController && KillerController != Player)
			{
				if (AUWPlayerState* KillerPS = Cast<AUWPlayerState>(KillerController->PlayerState))
				{
					KillerPS->AddScore(FlagCarrierKillPoints);
				}
			}
		}

		DropFlag(Player);
	}

	Super::OnPlayerDeath(Player, Killer);
}

void AUWCaptureTheFlagGameMode::OnGameEvent(const FUWScoreEventData& Event)
{
	// Handle flag capture events — scoring is handled internally by TryCaptureFlag,
	// but we must still call Super so stats/progression/leaderboard systems see the event.
	if (Event.EventType.MatchesTag(UWTags::Score_FlagCapture))
	{
		Super::OnGameEvent(Event);
		return;
	}

	// Handle flag return events — scoring is handled internally by ReturnFlag,
	// but we must still call Super so stats/progression/leaderboard systems see the event.
	if (Event.EventType.MatchesTag(UWTags::Score_FlagReturn))
	{
		Super::OnGameEvent(Event);
		return;
	}

	// Delegate everything else to base (kills, etc.)
	Super::OnGameEvent(Event);
}

// ========== Internal ==========

FVector AUWCaptureTheFlagGameMode::GetFlagBaseLocation(int32 TeamId) const
{
	if (TeamId == UWTeam::Team1 && Team1FlagSpawn)
	{
		return Team1FlagSpawn->GetActorLocation();
	}
	if (TeamId == UWTeam::Team2 && Team2FlagSpawn)
	{
		return Team2FlagSpawn->GetActorLocation();
	}
	return FVector::ZeroVector;
}

FUWFlagData* AUWCaptureTheFlagGameMode::GetMutableFlagData(int32 TeamId)
{
	for (FUWFlagData& Data : FlagDataArray)
	{
		if (Data.OwningTeamId == TeamId)
		{
			return &Data;
		}
	}
	return nullptr;
}

void AUWCaptureTheFlagGameMode::TickFlagProximity()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		APawn* Pawn = PC->GetPawn();
		if (!Pawn)
		{
			continue;
		}

		AUWPlayerState* PS = Cast<AUWPlayerState>(PC->PlayerState);
		if (!PS || !PS->IsOnTeam())
		{
			continue;
		}

		FVector PlayerLoc = Pawn->GetActorLocation();
		int32 PlayerTeam = PS->GetTeamId();

		// Check if player is near an enemy flag (pickup)
		for (FUWFlagData& Data : FlagDataArray)
		{
			if (Data.OwningTeamId == PlayerTeam)
			{
				// This is the player's own team flag
				if (Data.State == EUWFlagState::Dropped)
				{
					// Check if close enough to return it
					float DistSq = FVector::DistSquared(PlayerLoc, Data.DroppedLocation);
					if (DistSq <= FMath::Square(FlagReturnRadius))
					{
						ReturnFlag(Data.OwningTeamId, PC);
					}
				}
				else if (Data.State == EUWFlagState::AtBase)
				{
					// Player at their own base with enemy flag -> capture
					if (IsCarryingFlag(PC))
					{
						float DistToBase = FVector::Dist(PlayerLoc, GetFlagBaseLocation(PlayerTeam));
						if (DistToBase <= FlagReturnRadius)
						{
							TryCaptureFlag(PC);
						}
					}
				}
			}
			else
			{
				// This is an enemy flag
				if (Data.State == EUWFlagState::AtBase)
				{
					float DistSq = FVector::DistSquared(PlayerLoc, GetFlagBaseLocation(Data.OwningTeamId));
					if (DistSq <= FMath::Square(FlagPickupRadius))
					{
						TryPickupFlag(PC, Data.OwningTeamId);
					}
				}
				else if (Data.State == EUWFlagState::Dropped)
				{
					float DistSq = FVector::DistSquared(PlayerLoc, Data.DroppedLocation);
					if (DistSq <= FMath::Square(FlagPickupRadius))
					{
						TryPickupFlag(PC, Data.OwningTeamId);
					}
				}
			}
		}
	}
}

void AUWCaptureTheFlagGameMode::TickAutoReturn(float DeltaSeconds)
{
	for (FUWFlagData& Data : FlagDataArray)
	{
		if (Data.State == EUWFlagState::Dropped)
		{
			Data.AutoReturnTimer -= DeltaSeconds;
			if (Data.AutoReturnTimer <= 0.0f)
			{
				ReturnFlag(Data.OwningTeamId, nullptr);
			}
		}
	}
}

void AUWCaptureTheFlagGameMode::TryCaptureFlag(AController* Player)
{
	if (!Player)
	{
		return;
	}

	AUWPlayerState* PS = Cast<AUWPlayerState>(Player->PlayerState);
	if (!PS)
	{
		return;
	}

	int32 CarriedFlagTeam = GetCarriedFlagTeam(Player);
	if (CarriedFlagTeam == 0)
	{
		return;
	}

	// Can only capture if your own flag is at base
	FUWFlagData* OwnFlagData = GetMutableFlagData(PS->GetTeamId());
	if (!OwnFlagData || OwnFlagData->State != EUWFlagState::AtBase)
	{
		return;
	}

	// Return the captured flag to its base
	FUWFlagData* CapturedFlagData = GetMutableFlagData(CarriedFlagTeam);
	if (!CapturedFlagData)
	{
		return;
	}

	CapturedFlagData->State = EUWFlagState::AtBase;
	CapturedFlagData->Carrier.Reset();
	CapturedFlagData->AutoReturnTimer = 0.0f;

	// Award score
	PS->AddScore(FlagCapturePoints);

	// Update team score
	AUWGameStateBase* UWGS = GetUWGameState();
	if (UWGS)
	{
		UWGS->AddTeamScore(PS->GetTeamId(), 1);
	}

	OnFlagCaptured.Broadcast(PS->GetTeamId(), PS);
	K2_OnFlagCaptured(PS->GetTeamId(), PS);

	UE_LOG(LogUWGameplay, Log, TEXT("CTF: %s captured Team %d flag! Team %d scores!"),
		*PS->GetPlayerName(), CarriedFlagTeam, PS->GetTeamId());
}

void AUWCaptureTheFlagGameMode::CheckCTFWinConditions()
{
	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS)
	{
		return;
	}

	// Check capture limit
	if (CaptureLimit > 0)
	{
		for (int32 TeamIdx = UWTeam::Team1; TeamIdx <= UWTeam::Team2; ++TeamIdx)
		{
			if (UWGS->GetTeamScore(TeamIdx) >= CaptureLimit)
			{
				EndMatch();
				return;
			}
		}
	}
}
