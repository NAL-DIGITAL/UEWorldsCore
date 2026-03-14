// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "UWKingOfTheHillGameMode.generated.h"

class AUWZone;
class AUWPlayerState;

/**
 * Hill state
 */
UENUM(BlueprintType)
enum class EUWHillState : uint8
{
	/** No team controls the hill */
	Neutral,
	/** A team is in the process of capturing */
	Capturing,
	/** A team fully controls the hill */
	Captured,
	/** Multiple teams are fighting over the hill */
	Contested
};

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWHillCapturedDelegate, int32, TeamId, float, CaptureTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWHillContestedDelegate, int32, NumTeamsContesting);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWHillNeutralizedDelegate, int32, PreviousOwnerTeamId);

/**
 * UWKingOfTheHillGameMode - Zone control game mode.
 * Teams compete to capture and hold a hill zone. Score ticks while controlling.
 * Capture progress is based on player count in the zone.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API AUWKingOfTheHillGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWKingOfTheHillGameMode();

	// ========== Configuration ==========

	/** Reference to the hill zone actor in the level */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW|KotH")
	TObjectPtr<AUWZone> HillZone;

	/** Match time limit in seconds (0 = no limit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|KotH")
	float TimeLimit = 600.0f;

	/** Score limit to win (team score, 0 = no limit) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|KotH", meta = (ClampMin = "0"))
	int32 ScoreLimitToWin = 250;

	/** Points per second while controlling the hill */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|KotH", meta = (ClampMin = "1"))
	int32 PointsPerSecond = 1;

	/** Base capture speed (progress per second with 1 player) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|KotH", meta = (ClampMin = "1.0"))
	float BaseCaptureSpeed = 10.0f;

	/** Additional capture speed per extra player in zone */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|KotH", meta = (ClampMin = "0.0"))
	float CaptureSpeedPerPlayer = 5.0f;

	/** Maximum capture progress (capture completes at this value) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|KotH", meta = (ClampMin = "10.0"))
	float MaxCaptureProgress = 100.0f;

	/** Decay speed when no one from the capturing team is on the hill */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UW|KotH", meta = (ClampMin = "0.0"))
	float CaptureDecaySpeed = 5.0f;

	// ========== State Queries ==========

	/** Get current hill state */
	UFUNCTION(BlueprintPure, Category = "UW|KotH")
	EUWHillState GetHillState() const { return HillState; }

	/** Get capture progress for a team (0 to MaxCaptureProgress) */
	UFUNCTION(BlueprintPure, Category = "UW|KotH")
	float GetCaptureProgress(int32 TeamId) const;

	/** Get capture progress as a percentage (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW|KotH")
	float GetCaptureProgressPercent(int32 TeamId) const;

	/** Get the team that currently controls the hill (0 = none) */
	UFUNCTION(BlueprintPure, Category = "UW|KotH")
	int32 GetControllingTeam() const { return ControllingTeamId; }

	/** Get number of players from a team currently in the zone */
	UFUNCTION(BlueprintPure, Category = "UW|KotH")
	int32 GetTeamPlayersInZone(int32 TeamId) const;

	// ========== Events ==========

	/** Called when a team captures the hill */
	UPROPERTY(BlueprintAssignable, Category = "UW|KotH|Events")
	FUWHillCapturedDelegate OnHillCaptured;

	/** Called when the hill becomes contested */
	UPROPERTY(BlueprintAssignable, Category = "UW|KotH|Events")
	FUWHillContestedDelegate OnHillContested;

	/** Called when the hill is neutralized (no longer controlled) */
	UPROPERTY(BlueprintAssignable, Category = "UW|KotH|Events")
	FUWHillNeutralizedDelegate OnHillNeutralized;

protected:
	virtual void BeginPlay() override;
	virtual void InitGameState() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void OnGameEvent(const FUWScoreEventData& Event) override;

	/** Blueprint event: hill captured */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|KotH|Events", meta = (DisplayName = "On Hill Captured"))
	void K2_OnHillCaptured(int32 TeamId);

	/** Blueprint event: hill contested */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|KotH|Events", meta = (DisplayName = "On Hill Contested"))
	void K2_OnHillContested(int32 NumTeamsContesting);

	/** Blueprint event: hill neutralized */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW|KotH|Events", meta = (DisplayName = "On Hill Neutralized"))
	void K2_OnHillNeutralized(int32 PreviousOwnerTeamId);

private:
	/** Current hill state */
	EUWHillState HillState = EUWHillState::Neutral;

	/** Team currently controlling the hill (0 = none) */
	int32 ControllingTeamId = 0;

	/** Capture progress per team. Key = TeamId, Value = progress (0 to MaxCaptureProgress) */
	TMap<int32, float> CaptureProgressMap;

	/** Accumulator for score tick (fractional seconds) */
	float ScoreTickAccumulator = 0.0f;

	/** Count players per team in the zone */
	TMap<int32, int32> CountTeamsInZone() const;

	/** Update capture logic each tick */
	void TickCapture(float DeltaSeconds);

	/** Award score ticks to controlling team */
	void TickScoring(float DeltaSeconds);

	/** Check win conditions specific to KotH */
	void CheckKotHWinConditions();

	/** Set the hill state, broadcasting events on change */
	void SetHillState(EUWHillState NewState, int32 RelevantTeamId = 0);
};
