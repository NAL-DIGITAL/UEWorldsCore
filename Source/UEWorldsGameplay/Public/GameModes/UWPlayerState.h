// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "GameModes/UWScoreTypes.h"
#include "UWPlayerState.generated.h"

/**
 * UWPlayerState - Player state with scoring and team support.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API AUWPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	AUWPlayerState();

	// ========== Team ==========

	/** Get team ID (0=None, 1-254=valid, 255=Spectator) */
	UFUNCTION(BlueprintPure, Category = "UW|Team")
	int32 GetTeamId() const { return TeamId; }

	/** Set team ID */
	UFUNCTION(BlueprintCallable, Category = "UW|Team")
	void SetTeamId(int32 NewTeamId);

	/** Is on same team as other player? */
	UFUNCTION(BlueprintPure, Category = "UW|Team")
	bool IsSameTeam(const AUWPlayerState* Other) const;

	/** Is on a team? */
	UFUNCTION(BlueprintPure, Category = "UW|Team")
	bool IsOnTeam() const { return UWTeam::IsValidTeam(TeamId); }

	// ========== Stats ==========

	/** Get player stats */
	UFUNCTION(BlueprintPure, Category = "UW|Stats")
	const FUWPlayerStats& GetStats() const { return Stats; }

	/** Get current score */
	UFUNCTION(BlueprintPure, Category = "UW|Stats")
	int32 GetTotalScore() const { return Stats.Score; }

	/** Get kills */
	UFUNCTION(BlueprintPure, Category = "UW|Stats")
	int32 GetKills() const { return Stats.Kills; }

	/** Get deaths */
	UFUNCTION(BlueprintPure, Category = "UW|Stats")
	int32 GetDeaths() const { return Stats.Deaths; }

	/** Get assists */
	UFUNCTION(BlueprintPure, Category = "UW|Stats")
	int32 GetAssists() const { return Stats.Assists; }

	/** Get K/D ratio */
	UFUNCTION(BlueprintPure, Category = "UW|Stats")
	float GetKDRatio() const { return Stats.GetKDRatio(); }

	/** Get current kill streak */
	UFUNCTION(BlueprintPure, Category = "UW|Stats")
	int32 GetCurrentStreak() const { return Stats.CurrentStreak; }

	// ========== Score Modification ==========

	/** Add score */
	UFUNCTION(BlueprintCallable, Category = "UW|Stats")
	void AddScore(int32 Amount);

	/** Record a kill */
	UFUNCTION(BlueprintCallable, Category = "UW|Stats")
	void RecordKill(AUWPlayerState* Victim, bool bHeadshot = false);

	/** Record a death */
	UFUNCTION(BlueprintCallable, Category = "UW|Stats")
	void RecordDeath(AUWPlayerState* Killer);

	/** Record an assist */
	UFUNCTION(BlueprintCallable, Category = "UW|Stats")
	void RecordAssist(AUWPlayerState* Killer, AUWPlayerState* Victim);

	/** Record damage dealt */
	UFUNCTION(BlueprintCallable, Category = "UW|Stats")
	void RecordDamage(float DamageDealt, float DamageReceived);

	/** Add custom stat */
	UFUNCTION(BlueprintCallable, Category = "UW|Stats")
	void AddCustomStat(FGameplayTag StatTag, int32 Amount = 1);

	/** Reset stats */
	UFUNCTION(BlueprintCallable, Category = "UW|Stats")
	void ResetStats();

	// ========== Events ==========

	/** Called when score changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWScoreChangedDelegate OnScoreChanged;

	/** Called when team changes */
	DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTeamChangedDelegate, AUWPlayerState*, PlayerState, int32, NewTeamId);
	UPROPERTY(BlueprintAssignable, Category = "UW|Events")
	FUWTeamChangedDelegate OnTeamChanged;

protected:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void CopyProperties(APlayerState* PlayerState) override;

	UFUNCTION()
	void OnRep_TeamId();

	UFUNCTION()
	void OnRep_Stats();

private:
	/** Player's team (0=None, 1-254=valid, 255=Spectator) */
	UPROPERTY(ReplicatedUsing = OnRep_TeamId)
	int32 TeamId = UWTeam::None;

	/** Player stats */
	UPROPERTY(ReplicatedUsing = OnRep_Stats)
	FUWPlayerStats Stats;

	/** Cached last score for delta calculation */
	int32 LastReplicatedScore = 0;
};
