// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "UWCaptureTheFlagGameMode.generated.h"

class AUWPlayerState;

/**
 * Flag state
 */
UENUM(BlueprintType)
enum class EUWFlagState : uint8
{
	/** Flag is at its base */
	AtBase,
	/** Flag is being carried by a player */
	Carried,
	/** Flag has been dropped on the ground */
	Dropped
};

/**
 * Per-team flag data (replicated)
 */
USTRUCT(BlueprintType)
struct FUWFlagData
{
	GENERATED_BODY()

	/** Which team owns this flag */
	UPROPERTY(BlueprintReadOnly, Category = "UW|CTF")
	int32 OwningTeamId = 0;

	/** Current flag state */
	UPROPERTY(BlueprintReadOnly, Category = "UW|CTF")
	EUWFlagState State = EUWFlagState::AtBase;

	/** Player carrying the flag (nullptr if not carried) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|CTF")
	TWeakObjectPtr<AController> Carrier;

	/** World location where the flag was dropped */
	UPROPERTY(BlueprintReadOnly, Category = "UW|CTF")
	FVector DroppedLocation = FVector::ZeroVector;

	/** Time remaining before auto-return (when dropped) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|CTF")
	float AutoReturnTimer = 0.0f;
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWFlagPickedUpDelegate, int32, FlagTeamId, AUWPlayerState*, Carrier, FVector, PickupLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWFlagDroppedDelegate, int32, FlagTeamId, AUWPlayerState*, LastCarrier, FVector, DropLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFlagCapturedDelegate, int32, CapturingTeamId, AUWPlayerState*, Capturer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFlagReturnedDelegate, int32, FlagTeamId, AUWPlayerState*, Returner);

/**
 * UWCaptureTheFlagGameMode - Team-based Capture The Flag game mode.
 * Two teams, each with a flag. Grab the enemy flag and return it to your base to score.
 * Supports flag pickup, drop, auto-return, and carrier tracking.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API AUWCaptureTheFlagGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWCaptureTheFlagGameMode();

	// ========== Configuration ==========

	/** Flag spawn location for Team 1 (place an actor in the level) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|CTF", meta = (DisplayName = "Team 1 Flag Spawn"))
	TObjectPtr<AActor> Team1FlagSpawn;

	/** Flag spawn location for Team 2 (place an actor in the level) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|CTF", meta = (DisplayName = "Team 2 Flag Spawn"))
	TObjectPtr<AActor> Team2FlagSpawn;

	/** Captures required to win */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|CTF", meta = (ClampMin = "1"))
	int32 CaptureLimit = 3;

	/** Match time limit in seconds (0 = no limit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|CTF")
	float TimeLimit = 600.0f;

	/** Radius for flag pickup zone */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|CTF", meta = (ClampMin = "50.0"))
	float FlagPickupRadius = 150.0f;

	/** Radius for flag return zone (at base) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|CTF", meta = (ClampMin = "50.0"))
	float FlagReturnRadius = 200.0f;

	/** Time in seconds before a dropped flag auto-returns */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|CTF", meta = (ClampMin = "5.0"))
	float FlagAutoReturnTime = 30.0f;

	/** Points awarded for a flag capture */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|CTF")
	int32 FlagCapturePoints = 500;

	/** Points awarded for returning your team's flag */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|CTF")
	int32 FlagReturnPoints = 100;

	/** Points awarded for killing the flag carrier */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|CTF")
	int32 FlagCarrierKillPoints = 150;

	// ========== State Queries ==========

	/** Get flag data for a team */
	UFUNCTION(BlueprintPure, Category = "UW|CTF")
	FUWFlagData GetFlagData(int32 TeamId) const;

	/** Get the flag state for a team */
	UFUNCTION(BlueprintPure, Category = "UW|CTF")
	EUWFlagState GetFlagState(int32 TeamId) const;

	/** Get the controller carrying a team's flag (nullptr if not carried) */
	UFUNCTION(BlueprintPure, Category = "UW|CTF")
	AController* GetFlagCarrier(int32 TeamId) const;

	/** Is the given player carrying a flag? */
	UFUNCTION(BlueprintPure, Category = "UW|CTF")
	bool IsCarryingFlag(AController* Player) const;

	/** Get the team ID of the flag the player is carrying (0 if none) */
	UFUNCTION(BlueprintPure, Category = "UW|CTF")
	int32 GetCarriedFlagTeam(AController* Player) const;

	// ========== Flag Actions ==========

	/** Attempt to pick up a flag at the given location (called by overlap detection) */
	UFUNCTION(BlueprintCallable, Category = "UW|CTF")
	bool TryPickupFlag(AController* Player, int32 FlagTeamId);

	/** Force-drop the flag the player is carrying */
	UFUNCTION(BlueprintCallable, Category = "UW|CTF")
	void DropFlag(AController* Player);

	/** Return a flag to its base */
	UFUNCTION(BlueprintCallable, Category = "UW|CTF")
	void ReturnFlag(int32 FlagTeamId, AController* Returner);

	// ========== Events ==========

	/** Called when a flag is picked up */
	UPROPERTY(BlueprintAssignable, Category = "UW|CTF|Events")
	FUWFlagPickedUpDelegate OnFlagPickedUp;

	/** Called when a flag is dropped */
	UPROPERTY(BlueprintAssignable, Category = "UW|CTF|Events")
	FUWFlagDroppedDelegate OnFlagDropped;

	/** Called when a flag is captured (score!) */
	UPROPERTY(BlueprintAssignable, Category = "UW|CTF|Events")
	FUWFlagCapturedDelegate OnFlagCaptured;

	/** Called when a flag is returned to its base */
	UPROPERTY(BlueprintAssignable, Category = "UW|CTF|Events")
	FUWFlagReturnedDelegate OnFlagReturned;

protected:
	virtual void BeginPlay() override;
	virtual void InitGameState() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnPlayerDeath(AController* Player, AActor* Killer) override;
	virtual void OnGameEvent(const FUWScoreEventData& Event) override;

	/** Blueprint event: flag picked up */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|CTF|Events", meta = (DisplayName = "On Flag Picked Up"))
	void K2_OnFlagPickedUp(int32 FlagTeamId, AUWPlayerState* Carrier);

	/** Blueprint event: flag captured */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|CTF|Events", meta = (DisplayName = "On Flag Captured"))
	void K2_OnFlagCaptured(int32 CapturingTeamId, AUWPlayerState* Capturer);

private:
	/** Per-team flag data. Index 0 = Team1, Index 1 = Team2 */
	TArray<FUWFlagData> FlagDataArray;

	/** Get flag spawn location for a team */
	FVector GetFlagBaseLocation(int32 TeamId) const;

	/** Internal helper to get mutable flag data */
	FUWFlagData* GetMutableFlagData(int32 TeamId);

	/** Check proximity of all players to flags and bases each tick */
	void TickFlagProximity();

	/** Tick auto-return timers for dropped flags */
	void TickAutoReturn(float DeltaSeconds);

	/** Attempt to capture a flag (player at their own base with enemy flag) */
	void TryCaptureFlag(AController* Player);

	/** Check win conditions specific to CTF */
	void CheckCTFWinConditions();
};
