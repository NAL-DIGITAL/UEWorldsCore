// Copyright NALWorlds Team. All Rights Reserved.

#include "GameModes/UWBattleRoyaleGameMode.h"
#include "BattleRoyale/UWShrinkingZone.h"
#include "Tags/UWBattleRoyaleTags.h"
#include "UWGameplay.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Core/UWGameplayTags.h"
#include "Objects/UWPickup.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY(LogUWBRMode);

// ========== Constructor ==========

AUWBattleRoyaleGameMode::AUWBattleRoyaleGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	// BR is FFA by default, squads use teams
	NumTeams = 0;
	RespawnDelay = 0.0f; // No respawns in BR
	bAutoStartMatch = false; // We control match flow manually
	MinPlayersToStart = 2;

	ShrinkingZoneClass = AUWShrinkingZone::StaticClass();
}

// ========== Lifecycle ==========

void AUWBattleRoyaleGameMode::BeginPlay()
{
	if (bEnableSquads)
	{
		// Calculate number of teams based on player count and squad size
		// Will be adjusted in PostLogin as players join
		NumTeams = FMath::Max(2, 100 / SquadSize); // Reasonable default
	}
	else
	{
		NumTeams = 0; // FFA
	}

	Super::BeginPlay();
}

void AUWBattleRoyaleGameMode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWBattleRoyaleGameMode, PlayersAlive);
	DOREPLIFETIME(AUWBattleRoyaleGameMode, TotalPlayers);
	DOREPLIFETIME(AUWBattleRoyaleGameMode, CurrentBRPhase);
}

void AUWBattleRoyaleGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	// Only accept new players during Warmup
	if (CurrentBRPhase == EUWBRPhase::Warmup)
	{
		TotalPlayers++;
		PlayersAlive++;
		OnAliveCountChanged.Broadcast(PlayersAlive);

		UE_LOG(LogUWBRMode, Log, TEXT("BR: Player %s joined. Total: %d, Alive: %d"),
			NewPlayer->PlayerState ? *NewPlayer->PlayerState->GetPlayerName() : TEXT("Unknown"),
			TotalPlayers, PlayersAlive);

		// Check if we can auto-start
		if (TotalPlayers >= MinPlayersToStart && CurrentBRPhase == EUWBRPhase::Warmup)
		{
			AUWGameStateBase* UWGS = GetUWGameState();
			if (UWGS && UWGS->GetMatchState() == EUWMatchState::WaitingToStart)
			{
				UWGS->SetMatchState(EUWMatchState::Warmup);

				// Start warmup timer
				GetWorldTimerManager().SetTimer(WarmupPhaseTimerHandle, [this]()
				{
					StartMatch();
				}, PreGameWarmupTime, false);

				UE_LOG(LogUWBRMode, Log, TEXT("BR: Minimum players reached. Starting warmup (%.1fs)"), PreGameWarmupTime);
			}
		}
	}
}

void AUWBattleRoyaleGameMode::Logout(AController* Exiting)
{
	APlayerController* PC = Cast<APlayerController>(Exiting);
	if (PC)
	{
		TWeakObjectPtr<APlayerController> WeakPC(PC);

		// If the player was alive, count them as eliminated
		if (!EliminatedPlayers.Contains(WeakPC) && CurrentBRPhase != EUWBRPhase::GameOver)
		{
			EliminatedPlayers.Add(WeakPC);

			if (PlayersAlive > 0)
			{
				PlayersAlive--;
				NextPlacement++;
				int32 Placement = TotalPlayers - NextPlacement + 1;
				PlayerPlacements.Add(WeakPC, Placement);
				OnAliveCountChanged.Broadcast(PlayersAlive);

				UE_LOG(LogUWBRMode, Log, TEXT("BR: Player disconnected. Placement #%d. %d players remain."),
					Placement, PlayersAlive);

				CheckVictory();
			}
		}
	}

	Super::Logout(Exiting);
}

void AUWBattleRoyaleGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Check for final circle transition
	if (CurrentBRPhase == EUWBRPhase::Playing && ShrinkingZone)
	{
		// Transition to Final when the zone has completed all phases or radius is very small
		if (ShrinkingZone->CurrentPhase >= ShrinkingZone->NumPhases &&
			!ShrinkingZone->bIsShrinking)
		{
			SetBRPhase(EUWBRPhase::Final);
			UE_LOG(LogUWBRMode, Log, TEXT("BR: Entered Final phase. Zone fully shrunk."));
		}
	}
}

// ========== Match Flow ==========

void AUWBattleRoyaleGameMode::StartMatch()
{
	Super::StartMatch();

	// Initialize placement counter
	NextPlacement = 0;

	UE_LOG(LogUWBRMode, Log, TEXT("BR: Match started with %d players. Beginning drop phase."), TotalPlayers);

	// Spawn shrinking zone (but don't start it yet)
	SpawnShrinkingZone();

	// Go to drop phase
	StartDropPhase();
}

void AUWBattleRoyaleGameMode::StartDropPhase()
{
	SetBRPhase(EUWBRPhase::Drop);

	UE_LOG(LogUWBRMode, Log, TEXT("BR: Drop phase started. Players have %.1fs to choose drop location."), DropPhaseTime);

	// Timer to end drop phase and force-drop remaining players
	GetWorldTimerManager().SetTimer(DropPhaseTimerHandle, [this]()
	{
		AutoDropRemainingPlayers();
		StartPlayingPhase();
	}, DropPhaseTime, false);
}

void AUWBattleRoyaleGameMode::StartPlayingPhase()
{
	SetBRPhase(EUWBRPhase::Playing);

	// Spawn loot across the map
	SpawnLoot();

	// Start the shrinking zone
	if (ShrinkingZone)
	{
		ShrinkingZone->StartGame();
		UE_LOG(LogUWBRMode, Log, TEXT("BR: Playing phase started. Zone shrinking activated."));
	}
	else
	{
		UE_LOG(LogUWBRMode, Warning, TEXT("BR: Playing phase started but no shrinking zone!"));
	}
}

void AUWBattleRoyaleGameMode::OnPlayerDrop(APlayerController* InPC, FVector InDropLocation)
{
	if (!InPC || !HasAuthority())
	{
		return;
	}

	if (CurrentBRPhase != EUWBRPhase::Drop)
	{
		UE_LOG(LogUWBRMode, Warning, TEXT("BR: Player tried to drop outside drop phase."));
		return;
	}

	TWeakObjectPtr<APlayerController> WeakPC(InPC);
	if (DroppedPlayers.Contains(WeakPC))
	{
		UE_LOG(LogUWBRMode, Warning, TEXT("BR: Player already dropped."));
		return;
	}

	DroppedPlayers.Add(WeakPC);

	// Find safe ground location below drop point
	FVector GroundLocation = FindGroundLocation(InDropLocation);

	// Teleport the player
	APawn* PlayerPawn = InPC->GetPawn();
	if (PlayerPawn)
	{
		PlayerPawn->SetActorLocation(GroundLocation);

		UE_LOG(LogUWBRMode, Log, TEXT("BR: Player %s dropped at (%s)"),
			InPC->PlayerState ? *InPC->PlayerState->GetPlayerName() : TEXT("Unknown"),
			*GroundLocation.ToString());
	}
	else
	{
		// Pawn doesn't exist yet, respawn at drop location
		AActor* TempStart = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), GroundLocation, FRotator::ZeroRotator);
		if (TempStart)
		{
			RestartPlayerAtPlayerStart(InPC, TempStart);
			TempStart->Destroy();
		}

		UE_LOG(LogUWBRMode, Log, TEXT("BR: Player %s dropped (respawned) at (%s)"),
			InPC->PlayerState ? *InPC->PlayerState->GetPlayerName() : TEXT("Unknown"),
			*GroundLocation.ToString());
	}

	OnPlayerDropped.Broadcast(InPC, GroundLocation);
	K2_OnPlayerDropped(InPC, GroundLocation);
}

void AUWBattleRoyaleGameMode::AutoDropRemainingPlayers()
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

		TWeakObjectPtr<APlayerController> WeakPC(PC);
		if (!DroppedPlayers.Contains(WeakPC))
		{
			// Auto-drop at a random point along the drop ship path
			FVector AutoDropLocation = GetRandomDropShipPoint();
			OnPlayerDrop(PC, AutoDropLocation);

			UE_LOG(LogUWBRMode, Log, TEXT("BR: Auto-dropping player %s"),
				PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("Unknown"));
		}
	}
}

// ========== Death/Elimination ==========

void AUWBattleRoyaleGameMode::OnPlayerDeath(AController* Player, AActor* InKiller)
{
	if (!Player || CurrentBRPhase == EUWBRPhase::GameOver || CurrentBRPhase == EUWBRPhase::Warmup)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Player);
	if (!PC)
	{
		return;
	}

	TWeakObjectPtr<APlayerController> WeakPC(PC);

	// Prevent double-elimination
	if (EliminatedPlayers.Contains(WeakPC))
	{
		return;
	}

	EliminatedPlayers.Add(WeakPC);
	PlayersAlive = FMath::Max(0, PlayersAlive - 1);
	NextPlacement++;
	int32 Placement = TotalPlayers - NextPlacement + 1;
	PlayerPlacements.Add(WeakPC, Placement);

	OnAliveCountChanged.Broadcast(PlayersAlive);

	// Award placement points
	AwardPlacementPoints(PC, Placement);

	// Award kill points to the killer
	if (InKiller && InKiller != Player->GetPawn())
	{
		AController* KillerController = nullptr;
		if (APawn* KillerPawn = Cast<APawn>(InKiller))
		{
			KillerController = KillerPawn->GetController();
		}
		else
		{
			KillerController = Cast<AController>(InKiller);
		}

		if (KillerController)
		{
			if (AUWPlayerState* KillerPS = Cast<AUWPlayerState>(KillerController->PlayerState))
			{
				KillerPS->AddScore(KillPoints);
			}
		}
	}

	OnPlayerEliminated.Broadcast(PC, Placement);
	K2_OnPlayerEliminated(PC, Placement);

	AUWPlayerState* VictimPS = Cast<AUWPlayerState>(PC->PlayerState);
	UE_LOG(LogUWBRMode, Log, TEXT("BR: %s eliminated. Placement #%d. %d players remain."),
		VictimPS ? *VictimPS->GetPlayerName() : TEXT("Unknown"),
		Placement, PlayersAlive);

	// Do NOT call Super - BR has no respawns
	// Instead, make the player a spectator
	PC->ChangeState(NAME_Spectating);

	CheckVictory();
}

void AUWBattleRoyaleGameMode::OnGameEvent(const FUWScoreEventData& Event)
{
	// Route kill events to ProcessKill for stat tracking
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

// ========== Victory ==========

void AUWBattleRoyaleGameMode::CheckVictory()
{
	if (CurrentBRPhase == EUWBRPhase::GameOver)
	{
		return;
	}

	if (bEnableSquads)
	{
		// Squad mode: check if only one squad has alive members
		TSet<int32> AliveTeams;
		UWorld* World = GetWorld();
		if (World)
		{
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				APlayerController* PC = It->Get();
				if (!PC)
				{
					continue;
				}

				TWeakObjectPtr<APlayerController> WeakPC(PC);
				if (EliminatedPlayers.Contains(WeakPC))
				{
					continue;
				}

				if (AUWPlayerState* PS = Cast<AUWPlayerState>(PC->PlayerState))
				{
					if (PS->IsOnTeam())
					{
						AliveTeams.Add(PS->GetTeamId());
					}
				}
			}
		}

		if (AliveTeams.Num() <= 1)
		{
			// Find a player from the winning squad
			APlayerController* WinnerPC = nullptr;
			if (World)
			{
				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					APlayerController* PC = It->Get();
					if (!PC)
					{
						continue;
					}
					TWeakObjectPtr<APlayerController> WeakPC(PC);
					if (!EliminatedPlayers.Contains(WeakPC))
					{
						WinnerPC = PC;
						break;
					}
				}
			}

			DeclareWinner(WinnerPC);
		}
	}
	else
	{
		// Solo mode: last player standing wins
		if (PlayersAlive <= 1)
		{
			// Find the last surviving player
			APlayerController* WinnerPC = nullptr;
			UWorld* World = GetWorld();
			if (World)
			{
				for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
				{
					APlayerController* PC = It->Get();
					if (!PC)
					{
						continue;
					}
					TWeakObjectPtr<APlayerController> WeakPC(PC);
					if (!EliminatedPlayers.Contains(WeakPC))
					{
						WinnerPC = PC;
						break;
					}
				}
			}

			DeclareWinner(WinnerPC);
		}
	}
}

void AUWBattleRoyaleGameMode::DeclareWinner(APlayerController* InWinnerPC)
{
	SetBRPhase(EUWBRPhase::GameOver);

	if (InWinnerPC)
	{
		// Award victory bonus and placement #1
		AwardPlacementPoints(InWinnerPC, 1);

		if (AUWPlayerState* WinnerPS = Cast<AUWPlayerState>(InWinnerPC->PlayerState))
		{
			WinnerPS->AddScore(VictoryBonusPoints);
		}

		UE_LOG(LogUWBRMode, Log, TEXT("BR: Victory! Winner: %s"),
			InWinnerPC->PlayerState ? *InWinnerPC->PlayerState->GetPlayerName() : TEXT("Unknown"));
	}
	else
	{
		UE_LOG(LogUWBRMode, Log, TEXT("BR: Game over. No winner (all players eliminated)."));
	}

	OnVictory.Broadcast(InWinnerPC);
	K2_OnVictory(InWinnerPC);

	// End the match
	EndMatch();
}

void AUWBattleRoyaleGameMode::AwardPlacementPoints(APlayerController* InPC, int32 InPlacement)
{
	if (!InPC)
	{
		return;
	}

	AUWPlayerState* PS = Cast<AUWPlayerState>(InPC->PlayerState);
	if (!PS)
	{
		return;
	}

	// Points scale inversely with placement number
	// #1 gets TotalPlayers * BasePlacementPoints, last place gets BasePlacementPoints
	int32 Points = FMath::Max(1, (TotalPlayers - InPlacement + 1)) * BasePlacementPoints;
	PS->AddScore(Points);

	UE_LOG(LogUWBRMode, Verbose, TEXT("BR: %s awarded %d placement points (place #%d)"),
		*PS->GetPlayerName(), Points, InPlacement);
}

// ========== Loot Spawning ==========

void AUWBattleRoyaleGameMode::SpawnLoot()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	int32 SpawnedCount = 0;

	for (const FUWBRLootSpawn& SpawnPoint : LootSpawnPoints)
	{
		// Roll for spawn chance
		if (FMath::FRand() > SpawnPoint.SpawnChance)
		{
			continue;
		}

		// Determine what to spawn based on loot tier
		TSubclassOf<AUWPickup> PickupClassToSpawn = LootPickupClass;
		if (!PickupClassToSpawn)
		{
			PickupClassToSpawn = AUWPickup::StaticClass();
		}

		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

		AUWPickup* Pickup = World->SpawnActor<AUWPickup>(
			PickupClassToSpawn,
			SpawnPoint.Location,
			FRotator::ZeroRotator,
			SpawnParams
		);

		if (Pickup)
		{
			// Configure pickup based on tier
			Pickup->bRespawns = false; // BR loot doesn't respawn

			// Set amount based on tier (higher tiers = better loot)
			if (SpawnPoint.LootTier == UWTags::LootTier_Common)
			{
				Pickup->Amount = 1;
			}
			else if (SpawnPoint.LootTier == UWTags::LootTier_Uncommon)
			{
				Pickup->Amount = 2;
			}
			else if (SpawnPoint.LootTier == UWTags::LootTier_Rare)
			{
				Pickup->Amount = 3;
			}
			else if (SpawnPoint.LootTier == UWTags::LootTier_Epic)
			{
				Pickup->Amount = 4;
			}
			else if (SpawnPoint.LootTier == UWTags::LootTier_Legendary)
			{
				Pickup->Amount = 5;
			}

			SpawnedLoot.Add(Pickup);
			SpawnedCount++;
		}
	}

	UE_LOG(LogUWBRMode, Log, TEXT("BR: Spawned %d/%d loot pickups"), SpawnedCount, LootSpawnPoints.Num());
}

// ========== Shrinking Zone ==========

void AUWBattleRoyaleGameMode::SpawnShrinkingZone()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (!ShrinkingZoneClass)
	{
		ShrinkingZoneClass = AUWShrinkingZone::StaticClass();
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	// Spawn at world origin (the zone center will be set by the zone actor)
	ShrinkingZone = World->SpawnActor<AUWShrinkingZone>(
		ShrinkingZoneClass,
		FVector::ZeroVector,
		FRotator::ZeroRotator,
		SpawnParams
	);

	if (ShrinkingZone)
	{
		UE_LOG(LogUWBRMode, Log, TEXT("BR: Shrinking zone spawned. Initial radius: %.0f, Phases: %d"),
			ShrinkingZone->InitialRadius, ShrinkingZone->NumPhases);
	}
	else
	{
		UE_LOG(LogUWBRMode, Error, TEXT("BR: Failed to spawn shrinking zone!"));
	}
}

// ========== State Queries ==========

bool AUWBattleRoyaleGameMode::IsPlayerEliminated(APlayerController* InPC) const
{
	if (!InPC)
	{
		return true;
	}
	TWeakObjectPtr<APlayerController> WeakPC(const_cast<APlayerController*>(InPC));
	return EliminatedPlayers.Contains(WeakPC);
}

int32 AUWBattleRoyaleGameMode::GetPlayerPlacement(APlayerController* InPC) const
{
	if (!InPC)
	{
		return 0;
	}
	TWeakObjectPtr<APlayerController> WeakPC(const_cast<APlayerController*>(InPC));
	const int32* Placement = PlayerPlacements.Find(WeakPC);
	return Placement ? *Placement : 0;
}

// ========== Phase Management ==========

void AUWBattleRoyaleGameMode::SetBRPhase(EUWBRPhase InNewPhase)
{
	if (CurrentBRPhase == InNewPhase)
	{
		return;
	}

	EUWBRPhase OldPhase = CurrentBRPhase;
	CurrentBRPhase = InNewPhase;

	OnBRPhaseChanged.Broadcast(InNewPhase);
	K2_OnBRPhaseChanged(InNewPhase);

	UE_LOG(LogUWBRMode, Log, TEXT("BR: Phase changed from %d to %d"), static_cast<uint8>(OldPhase), static_cast<uint8>(InNewPhase));
}

// ========== Utility ==========

FVector AUWBattleRoyaleGameMode::GetRandomDropShipPoint() const
{
	if (DropShipPath.Num() == 0)
	{
		// No path defined, use a random point near the origin
		return FVector(
			FMath::FRandRange(-10000.0f, 10000.0f),
			FMath::FRandRange(-10000.0f, 10000.0f),
			5000.0f // Drop from above
		);
	}

	if (DropShipPath.Num() == 1)
	{
		return DropShipPath[0];
	}

	// Pick a random segment and a random point along it
	int32 SegmentIndex = FMath::RandRange(0, DropShipPath.Num() - 2);
	float Alpha = FMath::FRand();
	return FMath::Lerp(DropShipPath[SegmentIndex], DropShipPath[SegmentIndex + 1], Alpha);
}

FVector AUWBattleRoyaleGameMode::FindGroundLocation(const FVector& InAirLocation) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return InAirLocation;
	}

	// Trace downward to find the ground
	FVector Start = FVector(InAirLocation.X, InAirLocation.Y, InAirLocation.Z + 1000.0f);
	FVector End = FVector(InAirLocation.X, InAirLocation.Y, InAirLocation.Z - 100000.0f);

	FHitResult HitResult;
	FCollisionQueryParams QueryParams;
	QueryParams.bTraceComplex = false;

	if (World->LineTraceSingleByChannel(HitResult, Start, End, ECC_WorldStatic, QueryParams))
	{
		// Place player slightly above ground
		return HitResult.Location + FVector(0.0f, 0.0f, 100.0f);
	}

	// Fallback: just use the air location
	return InAirLocation;
}
