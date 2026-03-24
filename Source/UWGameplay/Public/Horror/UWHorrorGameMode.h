// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "UWHorrorGameMode.generated.h"

class UUWSanityComponent;
class UUWDarknessDetectionComponent;
class UUWTensionManagerComponent;
class UUWThreatRadiusComponent;
class AUWHideSpot;
class AUWJumpscareVolume;
class AUWGameStateBase;

DECLARE_LOG_CATEGORY_EXTERN(LogUWHorrorMode, Log, All);

// ========== Enums ==========

/** Horror game phase */
UENUM(BlueprintType)
enum class EUWHorrorPhase : uint8
{
	/** Initial exploration, minimal threats, low tension */
	Calm,
	/** Threats begin spawning, sanity drains faster, tension rising */
	Building,
	/** Maximum threats, high sanity drain, jumpscare frequency up */
	Climax,
	/** Escape route opens, players rush to exit */
	Escape,
	/** Match over */
	GameOver
};

/** Horror match outcome */
UENUM(BlueprintType)
enum class EUWHorrorOutcome : uint8
{
	None,
	/** At least one player escaped */
	Escaped,
	/** All players dead or broken */
	AllDead,
	/** Time ran out with survivors */
	TimedOut
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWHorrorPhaseChangedDelegate, EUWHorrorPhase, OldPhase, EUWHorrorPhase, NewPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWPlayerSanityLowDelegate, APlayerController*, Player, float, SanityPercent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPlayerEscapedDelegate, APlayerController*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWAllPlayersDeadDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWThreatSpawnedDelegate, AActor*, ThreatActor);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWHorrorOutcomeDelegate, EUWHorrorOutcome, Outcome);

/**
 * AUWHorrorGameMode - Horror experience game mode.
 *
 * Orchestrates an escalating horror experience using the existing horror component
 * ecosystem: sanity, darkness detection, tension manager, threat radius, hide spots,
 * and jumpscare volumes. Players must survive (and optionally escape) while threats
 * hunt them and their sanity drains.
 *
 * Phase flow:
 *   Calm (30s) -> Building -> Climax -> Escape -> GameOver
 *
 * Authority-only: All spawning, phase transitions, and sanity manipulation
 * run on the server. Clients receive state via replicated properties.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API AUWHorrorGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWHorrorGameMode();

	// ========== Configuration: General ==========

	/** Maximum survival time in seconds. 0 = no time limit. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Config", meta = (ClampMin = "0.0"))
	float MaxSurvivalTime = 600.0f;

	/** If true, players must find an escape exit to win. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Config")
	bool bEscapeObjective = true;

	/** If true, dead players become spectators (no respawn). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Config")
	bool bPermaDeath = true;

	/** If true, low sanity triggers visual distortion effects. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Config")
	bool bSanityEffects = true;

	// ========== Configuration: Sanity ==========

	/** Base sanity drain per second (applied via UWSanityComponent). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Sanity", meta = (ClampMin = "0.0"))
	float SanityDrainRate = 0.5f;

	/** Multiplier applied to sanity drain when player is in darkness. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Sanity", meta = (ClampMin = "1.0"))
	float DarknessMultiplier = 2.0f;

	/** Sanity recovery rate per second while in a safe zone. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Sanity", meta = (ClampMin = "0.0"))
	float SafeZoneRecoveryRate = 5.0f;

	// ========== Configuration: Threats ==========

	/** Seconds between threat spawn attempts. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Threats", meta = (ClampMin = "5.0"))
	float ThreatSpawnInterval = 30.0f;

	/** Maximum number of threat actors alive at once. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Threats", meta = (ClampMin = "1"))
	int32 MaxActiveThreats = 3;

	/** Probability (0-1) that a proximity check triggers a jumpscare. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Threats", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float JumpscareChance = 0.3f;

	/** The actor class that represents the escape point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Objectives")
	TSubclassOf<AActor> EscapeActorClass;

	/** The actor class spawned as threats that hunt players. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Threats")
	TSubclassOf<AActor> ThreatActorClass;

	// ========== Configuration: Phase Timing ==========

	/** Duration of the Calm phase in seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Phases", meta = (ClampMin = "5.0"))
	float CalmPhaseDuration = 30.0f;

	/** Duration of the Building phase before transitioning to Climax. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Phases", meta = (ClampMin = "10.0"))
	float BuildingPhaseDuration = 120.0f;

	/** Duration of the Climax phase before escape opens. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Phases", meta = (ClampMin = "10.0"))
	float ClimaxPhaseDuration = 120.0f;

	/** Fraction of players that must be eliminated to force Climax early (0 = disabled). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW Horror|Phases", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float EliminationClimaxThreshold = 0.5f;

	// ========== Replicated State ==========

	/** Current horror phase. */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentPhase, Category = "UW Horror|State")
	EUWHorrorPhase CurrentPhase = EUWHorrorPhase::Calm;

	/** Elapsed match time in seconds. */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW Horror|State")
	float ElapsedTime = 0.0f;

	/** Number of surviving players. */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW Horror|State")
	int32 SurvivorsCount = 0;

	/** Whether the escape route is currently available. */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW Horror|State")
	bool bEscapeAvailable = false;

	/** Current threat level (0-1), affects spawn rates and behavior. */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW Horror|State")
	float ThreatLevel = 0.0f;

	/** Number of players who have escaped. */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW Horror|State")
	int32 EscapedCount = 0;

	/** Total players who entered the match. */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW Horror|State")
	int32 TotalPlayers = 0;

	// ========== Events ==========

	/** Fired when the horror phase changes. */
	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWHorrorPhaseChangedDelegate OnPhaseChanged;

	/** Fired when a player's sanity drops below 25%. */
	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWPlayerSanityLowDelegate OnPlayerSanityLow;

	/** Fired when a player reaches the escape point. */
	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWPlayerEscapedDelegate OnPlayerEscaped;

	/** Fired when all alive players are dead. */
	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWAllPlayersDeadDelegate OnAllPlayersDead;

	/** Fired when a new threat actor is spawned. */
	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWThreatSpawnedDelegate OnThreatSpawned;

	/** Fired when the match concludes with an outcome. */
	UPROPERTY(BlueprintAssignable, Category = "UW Horror|Events")
	FUWHorrorOutcomeDelegate OnHorrorOutcome;

	// ========== Blueprint Events ==========

	/** Blueprint event: phase changed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Horror|Events", meta = (DisplayName = "On Horror Phase Changed"))
	void K2_OnPhaseChanged(EUWHorrorPhase OldPhase, EUWHorrorPhase NewPhase);

	/** Blueprint event: player escaped */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Horror|Events", meta = (DisplayName = "On Player Escaped"))
	void K2_OnPlayerEscaped(APlayerController* Player);

	/** Blueprint event: threat spawned */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Horror|Events", meta = (DisplayName = "On Threat Spawned"))
	void K2_OnThreatSpawned(AActor* ThreatActor);

	/** Blueprint event: match outcome */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Horror|Events", meta = (DisplayName = "On Horror Outcome"))
	void K2_OnHorrorOutcome(EUWHorrorOutcome Outcome);

	// ========== Public API ==========

	/** Get the current horror phase. */
	UFUNCTION(BlueprintPure, Category = "UW Horror")
	EUWHorrorPhase GetCurrentHorrorPhase() const { return CurrentPhase; }

	/** Get the number of active threat actors. */
	UFUNCTION(BlueprintPure, Category = "UW Horror")
	int32 GetActiveThreatCount() const;

	/** Get the current threat level (0-1). */
	UFUNCTION(BlueprintPure, Category = "UW Horror")
	float GetThreatLevel() const { return ThreatLevel; }

	/** Manually report that a player has reached the escape point. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW Horror")
	void ReportPlayerEscaped(APlayerController* Player);

	/** Manually report that a threat was killed or despawned. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW Horror")
	void ReportThreatDestroyed(AActor* ThreatActor);

	/** Force transition to a specific phase (debug/designer use). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW Horror")
	void ForcePhaseTransition(EUWHorrorPhase NewPhase);

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void StartMatch() override;
	virtual void EndMatch() override;
	virtual void OnPlayerDeath(AController* Player, AActor* Killer) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	// ========== Phase Management ==========

	/** Set horror phase and broadcast events. */
	void SetHorrorPhase(EUWHorrorPhase NewPhase);

	/** Update phase based on elapsed time and conditions. */
	void UpdatePhaseProgression(float DeltaSeconds);

	/** Check if early phase transitions should occur (elimination threshold). */
	bool ShouldForceClimaxEarly() const;

	// ========== Threat Management ==========

	/** Attempt to spawn a threat actor at a suitable location. */
	void SpawnThreat();

	/** Find a spawn location for a threat, away from all players by MinDistance. */
	FVector FindThreatSpawnLocation(float MinDistance) const;

	/** Clean up dead/invalid threat references. */
	void CleanupDeadThreats();

	// ========== Sanity Management ==========

	/** Configure sanity components on all player pawns based on mode settings. */
	void ConfigurePlayerSanity();

	/** Apply per-tick sanity updates driven by game mode settings. */
	void UpdatePlayerSanity(float DeltaSeconds);

	/** Check for low sanity events across all players. */
	void CheckSanityEvents();

	// ========== Tension Integration ==========

	/** Update the tension manager with current threat level data. */
	void UpdateTensionManager(float DeltaSeconds);

	/** Get or create the tension manager component on the game state. */
	UUWTensionManagerComponent* GetTensionManager() const;

	// ========== Escape Management ==========

	/** Enable the escape route (find and activate escape actors). */
	void EnableEscapeRoute();

	/** Check if a player has overlapped/reached an escape actor. */
	void CheckEscapeOverlaps();

	/** Find all escape actors in the level. */
	void CollectEscapeActors();

	// ========== Win/Loss Conditions ==========

	/** Check all game-over conditions. */
	void CheckGameOverConditions();

	/** Handle match over: all players dead. */
	void HandleAllPlayersDead();

	/** Handle match over: at least one player escaped. */
	void HandleEscapeVictory();

	/** Handle match over: time ran out. */
	void HandleTimeUp();

	/** End the horror match with a specific outcome. */
	void EndHorrorMatch(EUWHorrorOutcome Outcome);

	// ========== Utility ==========

	/** Check if all non-escaped players are dead. */
	bool AreAllPlayersDead() const;

	/** Count alive, non-escaped, non-spectating players. */
	int32 CountAlivePlayers() const;

	/** Get player count (connected). */
	int32 GetPlayerCount() const;

	/** Get the sanity component from a player pawn. */
	UUWSanityComponent* GetPlayerSanity(APlayerController* PC) const;

	/** Get the darkness detection component from a player pawn. */
	UUWDarknessDetectionComponent* GetPlayerDarkness(APlayerController* PC) const;

	// ========== State ==========

	/** Active threat actors (weak pointers for GC safety). */
	TArray<TWeakObjectPtr<AActor>> ActiveThreats;

	/** Players who have escaped (weak pointers). */
	TSet<TWeakObjectPtr<APlayerController>> EscapedPlayers;

	/** Players who have been eliminated (weak pointers). */
	TSet<TWeakObjectPtr<APlayerController>> EliminatedPlayers;

	/** Players who have had their low-sanity event fired this check (prevents spam). */
	TSet<TWeakObjectPtr<APlayerController>> LowSanityNotifiedPlayers;

	/** Cached escape actors in the level. */
	UPROPERTY()
	TArray<TObjectPtr<AActor>> CachedEscapeActors;

	/** Cached tension manager. */
	mutable TWeakObjectPtr<UUWTensionManagerComponent> CachedTensionManager;
	mutable bool bTensionManagerSearched = false;

	/** Timer for threat spawning. */
	FTimerHandle ThreatSpawnTimerHandle;

	/** Timer for delayed phase transitions. */
	FTimerHandle PhaseTimerHandle;

	/** Phase elapsed time (within current phase). */
	float PhaseElapsedTime = 0.0f;

	/** Whether the match outcome has been decided. */
	bool bMatchOutcomeDecided = false;

	/** Server time when match started. */
	float MatchStartServerTime = 0.0f;

	/** Sanity check interval timer. */
	float SanityCheckAccumulator = 0.0f;
	static constexpr float SanityCheckInterval = 1.0f;

	/** Escape overlap check interval. */
	float EscapeCheckAccumulator = 0.0f;
	static constexpr float EscapeCheckInterval = 0.5f;

	// ========== Replication Callbacks ==========

	UFUNCTION()
	void OnRep_CurrentPhase();
};
