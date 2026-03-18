// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameModes/UWGameModeBase.h"
#include "UWSportsGameMode.generated.h"

class AUWBall;
class AUWGoalVolume;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSportsGoalScoredDelegate, int32, Team, APawn*, Scorer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSportsPeriodDelegate, int32, Period);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWSportsHalftimeDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FUWSportsOvertimeDelegate);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSportsMatchEndedDelegate, int32, WinningTeam);

/**
 * AUWSportsGameMode - Sports match management with periods, halftime, overtime.
 * Spawns a ball, manages scoring via AUWGoalVolume delegates, handles period
 * transitions. Supports golden-goal overtime.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API AUWSportsGameMode : public AUWGameModeBase
{
	GENERATED_BODY()

public:
	AUWSportsGameMode();

	// ========== Match Configuration ==========

	/** Number of periods (e.g., 2 halves) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sports|Config")
	int32 PeriodsCount = 2;

	/** Duration of each period in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sports|Config")
	float PeriodDuration = 300.0f;

	/** Duration of halftime break in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sports|Config")
	float HalftimeBreak = 30.0f;

	/** Enable overtime if match is tied? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sports|Config")
	bool bEnableOvertime = true;

	/** Duration of overtime period in seconds */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sports|Config", meta = (EditCondition = "bEnableOvertime"))
	float OvertimeDuration = 120.0f;

	/** First goal in overtime wins? */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sports|Config", meta = (EditCondition = "bEnableOvertime"))
	bool bGoldenGoal = true;

	// ========== Ball Configuration ==========

	/** Ball class to spawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sports|Ball")
	TSubclassOf<AUWBall> BallClass;

	/** Location to spawn the ball */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Sports|Ball")
	FVector BallSpawnLocation = FVector::ZeroVector;

	// ========== State ==========

	/** The currently active ball */
	UPROPERTY(BlueprintReadOnly, Category = "UW|Sports|State")
	TObjectPtr<AUWBall> ActiveBall;

	/** Current period number (1-based) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Sports|State")
	int32 CurrentPeriod = 1;

	/** Time remaining in the current period */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Sports|State")
	float PeriodTimeRemaining = 0.0f;

	/** Team scores (index = team, 0-based; team 1 = index 0, team 2 = index 1) */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Sports|State")
	TArray<int32> TeamScores;

	/** Is the match currently in overtime? */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Sports|State")
	bool bInOvertime = false;

	/** Is the match currently in halftime? */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "UW|Sports|State")
	bool bInHalftime = false;

	// ========== Functions ==========

	/** Get score for a specific team (1-based team index) */
	UFUNCTION(BlueprintPure, Category = "UW|Sports")
	int32 GetTeamScore(int32 InTeamIndex) const;

	/** Get the team that is currently winning (-1 if tied) */
	UFUNCTION(BlueprintPure, Category = "UW|Sports")
	int32 GetWinningTeam() const;

	// ========== Events ==========

	UPROPERTY(BlueprintAssignable, Category = "UW|Sports|Events")
	FUWSportsGoalScoredDelegate OnGoalScoredEvent;

	UPROPERTY(BlueprintAssignable, Category = "UW|Sports|Events")
	FUWSportsPeriodDelegate OnPeriodStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|Sports|Events")
	FUWSportsPeriodDelegate OnPeriodEnded;

	UPROPERTY(BlueprintAssignable, Category = "UW|Sports|Events")
	FUWSportsHalftimeDelegate OnHalftimeStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|Sports|Events")
	FUWSportsOvertimeDelegate OnOvertimeStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW|Sports|Events")
	FUWSportsMatchEndedDelegate OnMatchEnded;

	/** Override base StartMatch to trigger sports match flow */
	virtual void StartMatch() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Called after StartMatch — spawns ball, starts first period */
	virtual void HandleMatchHasStarted();

	/** Start a specific period (1-based) */
	void StartPeriod(int32 Period);

	/** End the current period */
	void EndPeriod();

	/** Begin halftime break */
	void StartHalftime();

	/** Begin overtime */
	void StartOvertime();

	/** Called when a goal is scored via AUWGoalVolume */
	UFUNCTION()
	void OnGoalScored(int32 ScoringTeam, APawn* Scorer, int32 Points);

	/** Reset ball to center and players to spawn points */
	void ResetField();

	/** Check if the match should end */
	void CheckMatchEnd();

private:
	/** Spawn the ball at the configured location */
	void SpawnBall();

	/** Bind to all AUWGoalVolume delegates in the level */
	void BindGoalVolumes();

	/** Timer handle for halftime break */
	FTimerHandle HalftimeTimerHandle;

	/** Whether the match is actively counting down */
	bool bMatchActive = false;
};
