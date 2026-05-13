// Copyright NALWorlds Team. All Rights Reserved.

#include "Horror/UWHorrorGameMode.h"
#include "Horror/UWSanityComponent.h"
#include "Horror/UWDarknessDetectionComponent.h"
#include "Horror/UWTensionManagerComponent.h"
#include "Horror/UWThreatRadiusComponent.h"
#include "Horror/UWHideSpot.h"
#include "Horror/UWJumpscareVolume.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "Core/UWGameplayTags.h"
#include "Core/UWMessageTags.h"
#include "UWGameplay.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"

DEFINE_LOG_CATEGORY(LogUWHorrorMode);

// ========================================================================
// Constructor
// ========================================================================

AUWHorrorGameMode::AUWHorrorGameMode()
{
	// Horror is cooperative PvE — no teams
	NumTeams = 0;

	// Only 1 player needed
	MinPlayersToStart = 1;

	// Permadeath means no base-class respawn
	RespawnDelay = 0.0f;

	// We control match start ourselves
	bAutoStartMatch = true;

	// Need tick for phase progression and sanity management
	PrimaryActorTick.bCanEverTick = true;
}

// ========================================================================
// Replication
// ========================================================================

void AUWHorrorGameMode::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(AUWHorrorGameMode, CurrentPhase);
	DOREPLIFETIME(AUWHorrorGameMode, ElapsedTime);
	DOREPLIFETIME(AUWHorrorGameMode, SurvivorsCount);
	DOREPLIFETIME(AUWHorrorGameMode, bEscapeAvailable);
	DOREPLIFETIME(AUWHorrorGameMode, ThreatLevel);
	DOREPLIFETIME(AUWHorrorGameMode, EscapedCount);
	DOREPLIFETIME(AUWHorrorGameMode, TotalPlayers);
}

void AUWHorrorGameMode::OnRep_CurrentPhase()
{
	// Client-side notification — delegates are locally relevant
}

// ========================================================================
// Lifecycle
// ========================================================================

void AUWHorrorGameMode::BeginPlay()
{
	Super::BeginPlay();

	CollectEscapeActors();
}

void AUWHorrorGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);

	if (CurrentPhase == EUWHorrorPhase::Calm || CurrentPhase == EUWHorrorPhase::Building)
	{
		TotalPlayers++;
		SurvivorsCount++;
	}
}

void AUWHorrorGameMode::Logout(AController* Exiting)
{
	APlayerController* PC = Cast<APlayerController>(Exiting);
	if (PC && CurrentPhase != EUWHorrorPhase::GameOver)
	{
		TWeakObjectPtr<APlayerController> WeakPC(PC);

		if (!EliminatedPlayers.Contains(WeakPC) && !EscapedPlayers.Contains(WeakPC))
		{
			EliminatedPlayers.Add(WeakPC);
			SurvivorsCount = FMath::Max(0, SurvivorsCount - 1);

			UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Player disconnected. %d survivors remain."), SurvivorsCount);

			CheckGameOverConditions();
		}
	}

	Super::Logout(Exiting);
}

void AUWHorrorGameMode::StartMatch()
{
	Super::StartMatch();

	if (!HasAuthority())
	{
		return;
	}

	MatchStartServerTime = GetWorld()->GetTimeSeconds();
	ElapsedTime = 0.0f;
	PhaseElapsedTime = 0.0f;
	ThreatLevel = 0.0f;
	bEscapeAvailable = false;
	bMatchOutcomeDecided = false;
	EscapedCount = 0;

	// Count starting players
	SurvivorsCount = GetPlayerCount();
	TotalPlayers = SurvivorsCount;

	// Configure sanity components on all player pawns
	ConfigurePlayerSanity();

	// Ensure a tension manager exists on the game state
	GetTensionManager();

	// Start in Calm phase
	SetHorrorPhase(EUWHorrorPhase::Calm);

	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Match started with %d players. Calm phase for %.0fs."),
		TotalPlayers, CalmPhaseDuration);
}

void AUWHorrorGameMode::EndMatch()
{
	// Clean up timers
	GetWorldTimerManager().ClearTimer(ThreatSpawnTimerHandle);
	GetWorldTimerManager().ClearTimer(PhaseTimerHandle);

	Super::EndMatch();
}

void AUWHorrorGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!HasAuthority())
	{
		return;
	}

	AUWGameStateBase* UWGS = GetUWGameState();
	if (!UWGS || !UWGS->IsMatchInProgress())
	{
		return;
	}

	if (bMatchOutcomeDecided)
	{
		return;
	}

	// Update elapsed time
	ElapsedTime += DeltaSeconds;
	PhaseElapsedTime += DeltaSeconds;

	// Update threat level (rises over time, 0-1)
	if (MaxSurvivalTime > 0.0f)
	{
		ThreatLevel = FMath::Clamp(ElapsedTime / MaxSurvivalTime, 0.0f, 1.0f);
	}
	else
	{
		// Without a time limit, threat level rises gradually over 10 minutes
		ThreatLevel = FMath::Clamp(ElapsedTime / 600.0f, 0.0f, 1.0f);
	}

	// Phase progression
	UpdatePhaseProgression(DeltaSeconds);

	// Sanity updates
	UpdatePlayerSanity(DeltaSeconds);

	// Periodic sanity event checks
	SanityCheckAccumulator += DeltaSeconds;
	if (SanityCheckAccumulator >= SanityCheckInterval)
	{
		SanityCheckAccumulator -= SanityCheckInterval;
		CheckSanityEvents();
	}

	// Tension manager integration
	UpdateTensionManager(DeltaSeconds);

	// Clean up dead threats
	CleanupDeadThreats();

	// Escape overlap checks (only during Escape phase)
	if (CurrentPhase == EUWHorrorPhase::Escape && bEscapeAvailable)
	{
		EscapeCheckAccumulator += DeltaSeconds;
		if (EscapeCheckAccumulator >= EscapeCheckInterval)
		{
			EscapeCheckAccumulator -= EscapeCheckInterval;
			CheckEscapeOverlaps();
		}
	}

	// Time-up check
	if (MaxSurvivalTime > 0.0f && ElapsedTime >= MaxSurvivalTime)
	{
		HandleTimeUp();
	}
}

// ========================================================================
// Phase Management
// ========================================================================

void AUWHorrorGameMode::SetHorrorPhase(EUWHorrorPhase NewPhase)
{
	if (CurrentPhase == NewPhase)
	{
		return;
	}

	const EUWHorrorPhase OldPhase = CurrentPhase;
	CurrentPhase = NewPhase;
	PhaseElapsedTime = 0.0f;

	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Phase transition %d -> %d (Elapsed: %.1fs, ThreatLevel: %.2f)"),
		static_cast<uint8>(OldPhase), static_cast<uint8>(NewPhase), ElapsedTime, ThreatLevel);

	// Phase-specific setup
	switch (NewPhase)
	{
	case EUWHorrorPhase::Calm:
		// Minimal activity — let players explore
		break;

	case EUWHorrorPhase::Building:
	{
		// Start spawning threats on a timer
		float AdjustedInterval = ThreatSpawnInterval;
		GetWorldTimerManager().SetTimer(ThreatSpawnTimerHandle, this, &AUWHorrorGameMode::SpawnThreat,
			AdjustedInterval, true);

		UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Threat spawning started (interval: %.1fs)"), AdjustedInterval);
		break;
	}

	case EUWHorrorPhase::Climax:
	{
		// Accelerate threat spawning (50% faster)
		float ClimaxInterval = ThreatSpawnInterval * 0.5f;
		GetWorldTimerManager().ClearTimer(ThreatSpawnTimerHandle);
		GetWorldTimerManager().SetTimer(ThreatSpawnTimerHandle, this, &AUWHorrorGameMode::SpawnThreat,
			ClimaxInterval, true);

		UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Climax phase — threat interval: %.1fs"), ClimaxInterval);
		break;
	}

	case EUWHorrorPhase::Escape:
	{
		// Open escape route
		if (bEscapeObjective)
		{
			EnableEscapeRoute();
		}

		// Keep threat spawning active but don't accelerate further
		UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Escape phase — route %s"),
			bEscapeAvailable ? TEXT("OPEN") : TEXT("unavailable (no escape actors)"));
		break;
	}

	case EUWHorrorPhase::GameOver:
	{
		// Stop all threat spawning
		GetWorldTimerManager().ClearTimer(ThreatSpawnTimerHandle);
		break;
	}
	}

	// Broadcast events
	OnPhaseChanged.Broadcast(OldPhase, NewPhase);
	K2_OnPhaseChanged(OldPhase, NewPhase);

	// Broadcast gameplay message
	BroadcastGameplayMessage(UWTags::Message_Match_Started);
}

void AUWHorrorGameMode::UpdatePhaseProgression(float DeltaSeconds)
{
	switch (CurrentPhase)
	{
	case EUWHorrorPhase::Calm:
	{
		if (PhaseElapsedTime >= CalmPhaseDuration)
		{
			SetHorrorPhase(EUWHorrorPhase::Building);
		}
		break;
	}

	case EUWHorrorPhase::Building:
	{
		// Transition to Climax either by time or by elimination threshold
		if (PhaseElapsedTime >= BuildingPhaseDuration || ShouldForceClimaxEarly())
		{
			SetHorrorPhase(EUWHorrorPhase::Climax);
		}
		break;
	}

	case EUWHorrorPhase::Climax:
	{
		// Transition to Escape either by time or by elimination threshold
		if (PhaseElapsedTime >= ClimaxPhaseDuration)
		{
			SetHorrorPhase(EUWHorrorPhase::Escape);
		}
		break;
	}

	case EUWHorrorPhase::Escape:
	{
		// Game-over conditions are checked in CheckGameOverConditions,
		// called from various event handlers. No automatic time-based
		// transition out of Escape — it ends when players escape/die/time runs out.
		break;
	}

	case EUWHorrorPhase::GameOver:
		// Nothing to do
		break;
	}
}

bool AUWHorrorGameMode::ShouldForceClimaxEarly() const
{
	if (EliminationClimaxThreshold <= 0.0f || TotalPlayers <= 0)
	{
		return false;
	}

	int32 Eliminated = EliminatedPlayers.Num();
	float EliminatedFraction = static_cast<float>(Eliminated) / static_cast<float>(TotalPlayers);
	return EliminatedFraction >= EliminationClimaxThreshold;
}

void AUWHorrorGameMode::ForcePhaseTransition(EUWHorrorPhase NewPhase)
{
	if (!HasAuthority())
	{
		return;
	}

	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Forced phase transition to %d"), static_cast<uint8>(NewPhase));
	SetHorrorPhase(NewPhase);
}

// ========================================================================
// Threat Management
// ========================================================================

void AUWHorrorGameMode::SpawnThreat()
{
	if (!HasAuthority() || bMatchOutcomeDecided)
	{
		return;
	}

	if (!ThreatActorClass)
	{
		UE_LOG(LogUWHorrorMode, Warning, TEXT("Horror: No ThreatActorClass configured — cannot spawn threats."));
		return;
	}

	// Clean up before counting
	CleanupDeadThreats();

	if (ActiveThreats.Num() >= MaxActiveThreats)
	{
		UE_LOG(LogUWHorrorMode, Verbose, TEXT("Horror: Max threats (%d) reached, skipping spawn."), MaxActiveThreats);
		return;
	}

	// Find a spawn location away from players
	float MinSpawnDistance = 3000.0f;
	FVector SpawnLocation = FindThreatSpawnLocation(MinSpawnDistance);

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	AActor* SpawnedThreat = World->SpawnActor<AActor>(ThreatActorClass, SpawnLocation, FRotator::ZeroRotator, SpawnParams);

	if (SpawnedThreat)
	{
		ActiveThreats.Add(SpawnedThreat);

		// If the threat has a ThreatRadiusComponent, ensure it feeds tension
		if (UUWThreatRadiusComponent* ThreatRadius = SpawnedThreat->FindComponentByClass<UUWThreatRadiusComponent>())
		{
			ThreatRadius->bFeedsTensionManager = true;
			ThreatRadius->bAffectsSanity = true;
		}

		// Spawn a default AI controller if needed
		if (APawn* ThreatPawn = Cast<APawn>(SpawnedThreat))
		{
			if (!ThreatPawn->GetController())
			{
				ThreatPawn->SpawnDefaultController();
			}
		}

		UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Threat spawned at (%s). Active threats: %d/%d"),
			*SpawnLocation.ToString(), ActiveThreats.Num(), MaxActiveThreats);

		OnThreatSpawned.Broadcast(SpawnedThreat);
		K2_OnThreatSpawned(SpawnedThreat);
	}
	else
	{
		UE_LOG(LogUWHorrorMode, Warning, TEXT("Horror: Failed to spawn threat at (%s)"), *SpawnLocation.ToString());
	}
}

FVector AUWHorrorGameMode::FindThreatSpawnLocation(float MinDistance) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return FVector::ZeroVector;
	}

	// Collect player locations
	TArray<FVector> PlayerLocations;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		TWeakObjectPtr<APlayerController> WeakPC(PC);
		if (EliminatedPlayers.Contains(WeakPC) || EscapedPlayers.Contains(WeakPC))
		{
			continue;
		}

		APawn* Pawn = PC->GetPawn();
		if (IsValid(Pawn))
		{
			PlayerLocations.Add(Pawn->GetActorLocation());
		}
	}

	if (PlayerLocations.Num() == 0)
	{
		return FVector::ZeroVector;
	}

	// Compute centroid of players
	FVector Centroid = FVector::ZeroVector;
	for (const FVector& Loc : PlayerLocations)
	{
		Centroid += Loc;
	}
	Centroid /= static_cast<float>(PlayerLocations.Num());

	// Try random offsets from centroid, picking one that is at least MinDistance from all players
	constexpr int32 MaxAttempts = 20;
	for (int32 Attempt = 0; Attempt < MaxAttempts; ++Attempt)
	{
		// Random direction in XY plane, at MinDistance to 2x MinDistance
		float Angle = FMath::FRandRange(0.0f, 2.0f * PI);
		float Distance = FMath::FRandRange(MinDistance, MinDistance * 2.0f);
		FVector Candidate = Centroid + FVector(FMath::Cos(Angle) * Distance, FMath::Sin(Angle) * Distance, 0.0f);

		// Check that it's far enough from all players
		bool bFarEnough = true;
		for (const FVector& Loc : PlayerLocations)
		{
			if (FVector::Dist(Candidate, Loc) < MinDistance)
			{
				bFarEnough = false;
				break;
			}
		}

		if (bFarEnough)
		{
			// Trace down to find ground
			FVector TraceStart = FVector(Candidate.X, Candidate.Y, Centroid.Z + 5000.0f);
			FVector TraceEnd = FVector(Candidate.X, Candidate.Y, Centroid.Z - 10000.0f);

			FHitResult HitResult;
			FCollisionQueryParams QueryParams;
			QueryParams.bTraceComplex = false;

			if (World->LineTraceSingleByChannel(HitResult, TraceStart, TraceEnd, ECC_WorldStatic, QueryParams))
			{
				return HitResult.Location + FVector(0.0f, 0.0f, 100.0f);
			}

			// If no ground found, return at centroid height
			return FVector(Candidate.X, Candidate.Y, Centroid.Z);
		}
	}

	// Fallback: spawn at MinDistance behind the centroid
	FVector Fallback = Centroid + FVector(-MinDistance, 0.0f, 0.0f);
	UE_LOG(LogUWHorrorMode, Verbose, TEXT("Horror: Threat spawn location fallback used."));
	return Fallback;
}

void AUWHorrorGameMode::CleanupDeadThreats()
{
	ActiveThreats.RemoveAll([](const TWeakObjectPtr<AActor>& Weak)
	{
		return !Weak.IsValid();
	});
}

void AUWHorrorGameMode::ReportThreatDestroyed(AActor* ThreatActor)
{
	if (!ThreatActor || !HasAuthority())
	{
		return;
	}

	ActiveThreats.RemoveAll([ThreatActor](const TWeakObjectPtr<AActor>& Weak)
	{
		return !Weak.IsValid() || Weak.Get() == ThreatActor;
	});

	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Threat destroyed. Active threats: %d/%d"),
		ActiveThreats.Num(), MaxActiveThreats);
}

int32 AUWHorrorGameMode::GetActiveThreatCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AActor>& Weak : ActiveThreats)
	{
		if (Weak.IsValid())
		{
			Count++;
		}
	}
	return Count;
}

// ========================================================================
// Sanity Management
// ========================================================================

void AUWHorrorGameMode::ConfigurePlayerSanity()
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

		UUWSanityComponent* SanityComp = GetPlayerSanity(PC);
		if (SanityComp)
		{
			// Apply mode settings to the sanity component
			SanityComp->SanityDecayRate = SanityDrainRate;
			SanityComp->SanityRecoveryRate = SafeZoneRecoveryRate;
			SanityComp->ResetSanity();

			UE_LOG(LogUWHorrorMode, Verbose, TEXT("Horror: Configured sanity for %s (drain: %.1f/s, recovery: %.1f/s)"),
				PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("Unknown"),
				SanityDrainRate, SafeZoneRecoveryRate);
		}
	}
}

void AUWHorrorGameMode::UpdatePlayerSanity(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Apply phase-based sanity drain multiplier
	float PhaseDrainMultiplier = 1.0f;
	switch (CurrentPhase)
	{
	case EUWHorrorPhase::Calm:
		PhaseDrainMultiplier = 0.25f; // Minimal drain during calm
		break;
	case EUWHorrorPhase::Building:
		PhaseDrainMultiplier = 1.0f;
		break;
	case EUWHorrorPhase::Climax:
		PhaseDrainMultiplier = 1.5f; // Increased drain during climax
		break;
	case EUWHorrorPhase::Escape:
		PhaseDrainMultiplier = 1.25f;
		break;
	case EUWHorrorPhase::GameOver:
		return; // No drain after game over
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		TWeakObjectPtr<APlayerController> WeakPC(PC);
		if (EliminatedPlayers.Contains(WeakPC) || EscapedPlayers.Contains(WeakPC))
		{
			continue;
		}

		UUWSanityComponent* SanityComp = GetPlayerSanity(PC);
		if (!SanityComp)
		{
			continue;
		}

		// Update the decay rate on the sanity component based on darkness and phase
		UUWDarknessDetectionComponent* DarknessComp = GetPlayerDarkness(PC);
		bool bInDarkness = DarknessComp ? DarknessComp->bIsInDarkness : false;

		float EffectiveDrainRate = SanityDrainRate * PhaseDrainMultiplier;
		if (bInDarkness)
		{
			EffectiveDrainRate *= DarknessMultiplier;
		}

		// Apply the effective rate to the sanity component
		// The sanity component runs its own timer-based update; we dynamically adjust its rate
		SanityComp->SanityDecayRate = EffectiveDrainRate;
		SanityComp->SanityRecoveryRate = SafeZoneRecoveryRate;
	}
}

void AUWHorrorGameMode::CheckSanityEvents()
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
		if (EliminatedPlayers.Contains(WeakPC) || EscapedPlayers.Contains(WeakPC))
		{
			continue;
		}

		UUWSanityComponent* SanityComp = GetPlayerSanity(PC);
		if (!SanityComp)
		{
			continue;
		}

		float SanityPercent = SanityComp->GetSanityPercent();

		// Fire low sanity event when below 25%
		if (SanityPercent < 0.25f)
		{
			if (!LowSanityNotifiedPlayers.Contains(WeakPC))
			{
				LowSanityNotifiedPlayers.Add(WeakPC);
				OnPlayerSanityLow.Broadcast(PC, SanityPercent);

				UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: %s sanity LOW (%.1f%%)"),
					PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("Unknown"),
					SanityPercent * 100.0f);
			}
		}
		else if (SanityPercent >= 0.30f)
		{
			// Clear notification flag once sanity recovers above 30% (hysteresis)
			LowSanityNotifiedPlayers.Remove(WeakPC);
		}

		// If sanity is fully depleted and sanity effects are on, treat as incapacitation
		if (SanityPercent <= 0.0f && bSanityEffects)
		{
			// Sanity depletion kills the player (or incapacitates — we use death for simplicity)
			APawn* Pawn = PC->GetPawn();
			if (IsValid(Pawn))
			{
				UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: %s incapacitated by sanity depletion."),
					PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("Unknown"));

				OnPlayerDeath(PC, nullptr);
			}
		}
	}
}

// ========================================================================
// Tension Integration
// ========================================================================

void AUWHorrorGameMode::UpdateTensionManager(float DeltaSeconds)
{
	UUWTensionManagerComponent* TensionMgr = GetTensionManager();
	if (!TensionMgr)
	{
		return;
	}

	// Feed global tension based on current horror phase
	float TensionFeed = 0.0f;
	switch (CurrentPhase)
	{
	case EUWHorrorPhase::Calm:
		// Low ambient tension
		TensionFeed = 0.005f * DeltaSeconds;
		break;
	case EUWHorrorPhase::Building:
		TensionFeed = 0.02f * DeltaSeconds;
		break;
	case EUWHorrorPhase::Climax:
		TensionFeed = 0.05f * DeltaSeconds;
		break;
	case EUWHorrorPhase::Escape:
		TensionFeed = 0.04f * DeltaSeconds;
		break;
	case EUWHorrorPhase::GameOver:
		return;
	}

	if (TensionFeed > 0.0f)
	{
		TensionMgr->AddGlobalTension(TensionFeed);
	}
}

UUWTensionManagerComponent* AUWHorrorGameMode::GetTensionManager() const
{
	if (CachedTensionManager.IsValid())
	{
		return CachedTensionManager.Get();
	}

	if (bTensionManagerSearched)
	{
		return nullptr;
	}

	bTensionManagerSearched = true;

	// Look for TensionManager on GameState first
	AGameStateBase* GS = GameState;
	if (GS)
	{
		UUWTensionManagerComponent* Found = GS->FindComponentByClass<UUWTensionManagerComponent>();
		if (Found)
		{
			CachedTensionManager = Found;
			return Found;
		}

		// Create one if it doesn't exist
		UUWTensionManagerComponent* NewComp = NewObject<UUWTensionManagerComponent>(GS, TEXT("HorrorTensionManager"));
		if (NewComp)
		{
			NewComp->RegisterComponent();
			CachedTensionManager = NewComp;

			UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Created TensionManagerComponent on GameState."));
			return NewComp;
		}
	}

	return nullptr;
}

// ========================================================================
// Escape Management
// ========================================================================

void AUWHorrorGameMode::CollectEscapeActors()
{
	CachedEscapeActors.Empty();

	if (!EscapeActorClass)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor && Actor->IsA(EscapeActorClass))
		{
			CachedEscapeActors.Add(Actor);
		}
	}

	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Found %d escape actors of class %s"),
		CachedEscapeActors.Num(), *EscapeActorClass->GetName());
}

void AUWHorrorGameMode::EnableEscapeRoute()
{
	if (CachedEscapeActors.Num() == 0)
	{
		UE_LOG(LogUWHorrorMode, Warning, TEXT("Horror: No escape actors found — escape route cannot be enabled."));
		// Even without escape actors, set the flag so non-escape games can proceed
		bEscapeAvailable = !bEscapeObjective;
		return;
	}

	bEscapeAvailable = true;

	// Make escape actors visible/active
	for (TObjectPtr<AActor>& EscapeActor : CachedEscapeActors)
	{
		if (EscapeActor)
		{
			EscapeActor->SetActorHiddenInGame(false);
			EscapeActor->SetActorEnableCollision(true);

			UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Escape actor activated: %s at %s"),
				*EscapeActor->GetName(), *EscapeActor->GetActorLocation().ToString());
		}
	}
}

void AUWHorrorGameMode::CheckEscapeOverlaps()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	for (TObjectPtr<AActor>& EscapeActor : CachedEscapeActors)
	{
		if (!EscapeActor)
		{
			continue;
		}

		// Find overlapping actors with the escape point
		TArray<AActor*> OverlappingActors;
		EscapeActor->GetOverlappingActors(OverlappingActors, APawn::StaticClass());

		for (AActor* OverlapActor : OverlappingActors)
		{
			APawn* Pawn = Cast<APawn>(OverlapActor);
			if (!Pawn)
			{
				continue;
			}

			APlayerController* PC = Cast<APlayerController>(Pawn->GetController());
			if (!PC)
			{
				continue;
			}

			TWeakObjectPtr<APlayerController> WeakPC(PC);
			if (EscapedPlayers.Contains(WeakPC) || EliminatedPlayers.Contains(WeakPC))
			{
				continue;
			}

			// Player has reached the escape point
			ReportPlayerEscaped(PC);
		}
	}
}

void AUWHorrorGameMode::ReportPlayerEscaped(APlayerController* Player)
{
	if (!Player || !HasAuthority())
	{
		return;
	}

	TWeakObjectPtr<APlayerController> WeakPC(Player);

	if (EscapedPlayers.Contains(WeakPC) || EliminatedPlayers.Contains(WeakPC))
	{
		return;
	}

	EscapedPlayers.Add(WeakPC);
	EscapedCount++;
	SurvivorsCount = FMath::Max(0, SurvivorsCount - 1);

	// Make the player a spectator
	Player->ChangeState(NAME_Spectating);

	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: %s ESCAPED! (%d escaped, %d survivors remain)"),
		Player->PlayerState ? *Player->PlayerState->GetPlayerName() : TEXT("Unknown"),
		EscapedCount, SurvivorsCount);

	// Fire events
	OnPlayerEscaped.Broadcast(Player);
	K2_OnPlayerEscaped(Player);

	// Check if all remaining players are either escaped or dead
	CheckGameOverConditions();
}

// ========================================================================
// Player Death
// ========================================================================

void AUWHorrorGameMode::OnPlayerDeath(AController* Player, AActor* Killer)
{
	if (!Player)
	{
		return;
	}

	APlayerController* PC = Cast<APlayerController>(Player);
	if (!PC)
	{
		return;
	}

	TWeakObjectPtr<APlayerController> WeakPC(PC);

	// Prevent double elimination
	if (EliminatedPlayers.Contains(WeakPC) || EscapedPlayers.Contains(WeakPC))
	{
		return;
	}

	EliminatedPlayers.Add(WeakPC);
	SurvivorsCount = FMath::Max(0, SurvivorsCount - 1);

	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: %s eliminated. %d survivors remain."),
		PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("Unknown"),
		SurvivorsCount);

	if (bPermaDeath)
	{
		// Switch to spectator — no respawn
		PC->ChangeState(NAME_Spectating);
		// Do NOT call Super which would schedule a respawn
	}
	else
	{
		// Allow respawn via base class
		Super::OnPlayerDeath(Player, Killer);
		// Remove from eliminated set so they can play again
		EliminatedPlayers.Remove(WeakPC);
		SurvivorsCount++;
	}

	// Check game-over conditions after a short delay to let death fully register
	FTimerHandle CheckHandle;
	GetWorldTimerManager().SetTimer(CheckHandle, [this]()
	{
		CheckGameOverConditions();
	}, 0.1f, false);
}

// ========================================================================
// Win/Loss Conditions
// ========================================================================

void AUWHorrorGameMode::CheckGameOverConditions()
{
	if (bMatchOutcomeDecided || CurrentPhase == EUWHorrorPhase::GameOver)
	{
		return;
	}

	int32 AliveCount = CountAlivePlayers();

	// All active players are either dead or escaped
	if (AliveCount <= 0)
	{
		if (EscapedCount > 0)
		{
			HandleEscapeVictory();
		}
		else
		{
			HandleAllPlayersDead();
		}
	}
}

void AUWHorrorGameMode::HandleAllPlayersDead()
{
	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: ALL PLAYERS DEAD. Game over."));

	OnAllPlayersDead.Broadcast();
	EndHorrorMatch(EUWHorrorOutcome::AllDead);
}

void AUWHorrorGameMode::HandleEscapeVictory()
{
	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: ESCAPE VICTORY! %d players escaped."), EscapedCount);

	EndHorrorMatch(EUWHorrorOutcome::Escaped);
}

void AUWHorrorGameMode::HandleTimeUp()
{
	if (bMatchOutcomeDecided)
	{
		return;
	}

	int32 AliveCount = CountAlivePlayers();

	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: TIME UP. %d alive, %d escaped."), AliveCount, EscapedCount);

	if (EscapedCount > 0 || AliveCount > 0)
	{
		EndHorrorMatch(EUWHorrorOutcome::TimedOut);
	}
	else
	{
		EndHorrorMatch(EUWHorrorOutcome::AllDead);
	}
}

void AUWHorrorGameMode::EndHorrorMatch(EUWHorrorOutcome Outcome)
{
	if (bMatchOutcomeDecided)
	{
		return;
	}

	bMatchOutcomeDecided = true;

	SetHorrorPhase(EUWHorrorPhase::GameOver);

	// Destroy all active threats
	for (const TWeakObjectPtr<AActor>& ThreatWeak : ActiveThreats)
	{
		if (AActor* Threat = ThreatWeak.Get())
		{
			Threat->Destroy();
		}
	}
	ActiveThreats.Empty();

	OnHorrorOutcome.Broadcast(Outcome);
	K2_OnHorrorOutcome(Outcome);

	UE_LOG(LogUWHorrorMode, Log, TEXT("Horror: Match ended. Outcome: %d, Elapsed: %.1fs, Escaped: %d/%d, Eliminated: %d"),
		static_cast<uint8>(Outcome), ElapsedTime, EscapedCount, TotalPlayers, EliminatedPlayers.Num());

	EndMatch();
}

// ========================================================================
// Utility
// ========================================================================

bool AUWHorrorGameMode::AreAllPlayersDead() const
{
	return CountAlivePlayers() <= 0;
}

int32 AUWHorrorGameMode::CountAlivePlayers() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return 0;
	}

	int32 Count = 0;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}

		TWeakObjectPtr<APlayerController> WeakPC(const_cast<APlayerController*>(PC));

		// Skip escaped and eliminated players
		if (EscapedPlayers.Contains(WeakPC) || EliminatedPlayers.Contains(WeakPC))
		{
			continue;
		}

		// Check if the pawn is still valid (alive)
		APawn* Pawn = PC->GetPawn();
		if (IsValid(Pawn))
		{
			Count++;
		}
	}

	return Count;
}

int32 AUWHorrorGameMode::GetPlayerCount() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return 1;
	}

	int32 Count = 0;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (It->Get())
		{
			Count++;
		}
	}
	return FMath::Max(1, Count);
}

UUWSanityComponent* AUWHorrorGameMode::GetPlayerSanity(APlayerController* PC) const
{
	if (!PC)
	{
		return nullptr;
	}

	APawn* Pawn = PC->GetPawn();
	if (!IsValid(Pawn))
	{
		return nullptr;
	}

	return Pawn->FindComponentByClass<UUWSanityComponent>();
}

UUWDarknessDetectionComponent* AUWHorrorGameMode::GetPlayerDarkness(APlayerController* PC) const
{
	if (!PC)
	{
		return nullptr;
	}

	APawn* Pawn = PC->GetPawn();
	if (!IsValid(Pawn))
	{
		return nullptr;
	}

	return Pawn->FindComponentByClass<UUWDarknessDetectionComponent>();
}
