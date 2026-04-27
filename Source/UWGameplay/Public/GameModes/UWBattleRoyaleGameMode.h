// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "GameplayTagContainer.h"
#include "UWBattleRoyaleGameMode.generated.h"

class AUWShrinkingZone;
class AUWPlayerState;
class AUWPickup;

DECLARE_LOG_CATEGORY_EXTERN(LogUWBRMode, Log, All);

// ========== Enums ==========

/** Battle Royale game phase */
UENUM(BlueprintType)
enum class EUWBRPhase : uint8
{
	/** Pre-game warmup */
	Warmup,
	/** Players dropping from ship/bus */
	Drop,
	/** Main gameplay — zone shrinking, players fighting */
	Playing,
	/** Final circle — small zone, high damage */
	Final,
	/** Match over — winner declared */
	GameOver
};

// ========== Structs ==========

/** Loot spawn point definition */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWBRLootSpawn
{
	GENERATED_BODY()

	/** World location for the loot spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Loot")
	FVector Location = FVector::ZeroVector;

	/** Loot tier tag (UW.LootTier.Common, etc.) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Loot")
	FGameplayTag LootTier;

	/** Chance to spawn (0.0 to 1.0) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Loot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SpawnChance = 1.0f;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnPlayerDropped, APlayerController*, Player, FVector, DropLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnBRPlayerEliminated, APlayerController*, Player, int32, Placement);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnBRVictory, APlayerController*, Winner);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnAliveCountChanged, int32, PlayersAlive);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnBRPhaseChanged, EUWBRPhase, NewPhase);

/**
 * AUWBattleRoyaleGameMode - Battle Royale game mode with drop phase, shrinking zone,
 * elimination tracking, loot spawning, and placement scoring.
 * Supports both solo (FFA) and squad modes.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API AUWBattleRoyaleGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWBattleRoyaleGameMode();

	// ========== Configuration ==========

	/** Class to use for the shrinking zone actor */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|BattleRoyale|Config")
	TSubclassOf<AUWShrinkingZone> ShrinkingZoneClass;

	/** Duration of the drop phase in seconds */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|BattleRoyale|Config", meta = (ClampMin = "5.0"))
	float DropPhaseTime = 30.0f;

	/** Warmup duration before drop phase in seconds */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|BattleRoyale|Config", meta = (ClampMin = "0.0"))
	float PreGameWarmupTime = 10.0f;

	/** Waypoints defining the drop ship/bus flight path */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Config")
	TArray<FVector> DropShipPath;

	/** Loot spawn point definitions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|BattleRoyale|Config")
	TArray<FUWBRLootSpawn> LootSpawnPoints;

	/** Enable squad mode (team-based) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|BattleRoyale|Config")
	bool bEnableSquads = false;

	/** Squad size (only used when bEnableSquads is true) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|BattleRoyale|Config", meta = (ClampMin = "2", ClampMax = "4", EditCondition = "bEnableSquads"))
	int32 SquadSize = 4;

	/** Class to use for loot pickups */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|BattleRoyale|Config")
	TSubclassOf<AUWPickup> LootPickupClass;

	/** Points awarded for a kill */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|BattleRoyale|Scoring")
	int32 KillPoints = 100;

	/** Base placement points (multiplied by position) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|BattleRoyale|Scoring")
	int32 BasePlacementPoints = 50;

	/** Victory bonus points */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|BattleRoyale|Scoring")
	int32 VictoryBonusPoints = 500;

	// ========== Replicated State ==========

	/** Number of players currently alive */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|State")
	int32 PlayersAlive = 0;

	/** Total players that entered the match */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|State")
	int32 TotalPlayers = 0;

	/** Current BR phase */
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "UW|BattleRoyale|State")
	EUWBRPhase CurrentBRPhase = EUWBRPhase::Warmup;

	// ========== State Queries ==========

	/** Get the number of players still alive */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale")
	int32 GetPlayersAlive() const { return PlayersAlive; }

	/** Get the current BR phase */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale")
	EUWBRPhase GetCurrentBRPhase() const { return CurrentBRPhase; }

	/** Get the shrinking zone actor */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale")
	AUWShrinkingZone* GetShrinkingZone() const { return ShrinkingZone; }

	/** Check if a player has been eliminated */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale")
	bool IsPlayerEliminated(APlayerController* InPC) const;

	/** Get the placement position of an eliminated player (0 if still alive) */
	UFUNCTION(BlueprintPure, Category = "UW|BattleRoyale")
	int32 GetPlayerPlacement(APlayerController* InPC) const;

	// ========== Player Actions ==========

	/** Called when a player chooses to drop at a location */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW|BattleRoyale")
	void OnPlayerDrop(APlayerController* InPC, FVector InDropLocation);

	// ========== Delegates ==========

	/** Fired when a player drops from the ship */
	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Events")
	FUWOnPlayerDropped OnPlayerDropped;

	/** Fired when a player is eliminated (with their placement) */
	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Events")
	FUWOnBRPlayerEliminated OnPlayerEliminated;

	/** Fired when a player wins */
	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Events")
	FUWOnBRVictory OnVictory;

	/** Fired when the alive count changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Events")
	FUWOnAliveCountChanged OnAliveCountChanged;

	/** Fired when the BR phase changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|BattleRoyale|Events")
	FUWOnBRPhaseChanged OnBRPhaseChanged;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void StartMatch() override;
	virtual void OnPlayerDeath(AController* Player, AActor* InKiller) override;
	virtual void OnGameEvent(const FUWScoreEventData& Event) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;
	virtual void Logout(AController* Exiting) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event: player dropped */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|BattleRoyale|Events", meta = (DisplayName = "On Player Dropped"))
	void K2_OnPlayerDropped(APlayerController* Player, FVector DropLocation);

	/** Blueprint event: player eliminated */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|BattleRoyale|Events", meta = (DisplayName = "On Player Eliminated"))
	void K2_OnPlayerEliminated(APlayerController* Player, int32 Placement);

	/** Blueprint event: victory */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|BattleRoyale|Events", meta = (DisplayName = "On Victory"))
	void K2_OnVictory(APlayerController* Winner);

	/** Blueprint event: phase changed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|BattleRoyale|Events", meta = (DisplayName = "On Phase Changed"))
	void K2_OnBRPhaseChanged(EUWBRPhase NewPhase);

private:
	/** The shrinking zone actor */
	UPROPERTY()
	TObjectPtr<AUWShrinkingZone> ShrinkingZone;

	/** Set of eliminated player controllers */
	TSet<TWeakObjectPtr<APlayerController>> EliminatedPlayers;

	/** Map of eliminated players to their placement (1 = last eliminated, TotalPlayers = first eliminated) */
	TMap<TWeakObjectPtr<APlayerController>, int32> PlayerPlacements;

	/** Set of players who have dropped */
	TSet<TWeakObjectPtr<APlayerController>> DroppedPlayers;

	/** Spawned loot pickup actors for cleanup */
	TArray<TWeakObjectPtr<AActor>> SpawnedLoot;

	/** Timer handles */
	FTimerHandle DropPhaseTimerHandle;
	FTimerHandle WarmupPhaseTimerHandle;
	FTimerHandle AutoDropTimerHandle;

	/** Next elimination placement number (counted down from TotalPlayers) */
	int32 NextPlacement = 0;

	/** Spawn the shrinking zone actor */
	void SpawnShrinkingZone();

	/** Transition to drop phase */
	void StartDropPhase();

	/** Transition to playing phase */
	void StartPlayingPhase();

	/** Spawn loot at configured spawn points */
	void SpawnLoot();

	/** Check for victory conditions */
	void CheckVictory();

	/** Declare a winner */
	void DeclareWinner(APlayerController* InWinnerPC);

	/** Award placement points based on how long the player survived */
	void AwardPlacementPoints(APlayerController* InPC, int32 InPlacement);

	/** Set the BR phase and broadcast */
	void SetBRPhase(EUWBRPhase InNewPhase);

	/** Auto-drop players who haven't dropped when the drop phase ends */
	void AutoDropRemainingPlayers();

	/** Get a random point along the drop ship path */
	FVector GetRandomDropShipPoint() const;

	/** Find a safe ground location below a point */
	FVector FindGroundLocation(const FVector& InAirLocation) const;
};
