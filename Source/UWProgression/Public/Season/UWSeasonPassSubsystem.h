// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Season/UWSeasonTypes.h"
#include "UWSeasonPassSubsystem.generated.h"

/**
 * UWSeasonPassSubsystem - Manages season/battle pass progression.
 *
 * Tracks the active season definition, per-player XP/tier progress,
 * challenge completion, reward claiming, and passive XP accumulation.
 * Persists to a dedicated save slot via UGameplayStatics.
 */
UCLASS()
class UWPROGRESSION_API UUWSeasonPassSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ========== Season Management ==========

	/** Register (or replace) a season definition. If the season is currently Active, it becomes the active season. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Management")
	void RegisterSeason(const FUWSeasonDefinition& Definition);

	/** Get a pointer to the active season definition, or nullptr if none is active. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Management")
	bool GetActiveSeason(FUWSeasonDefinition& OutSeason) const;

	/** Get the lifecycle state of the active season. Returns Expired if no season is registered. */
	UFUNCTION(BlueprintPure, Category = "UW Season|Management")
	EUWSeasonState GetSeasonState() const;

	/** Get time remaining in the active season. */
	UFUNCTION(BlueprintPure, Category = "UW Season|Management")
	FTimespan GetTimeRemaining() const;

	// ========== Player Progress ==========

	/** Get the player's current tier in the active season. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Progress")
	int32 GetPlayerTier(const FString& PlayerID) const;

	/** Get the player's total season XP. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Progress")
	int32 GetPlayerSeasonXP(const FString& PlayerID) const;

	/** Grant season XP to a player. May trigger one or more tier-up events. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Progress")
	void AddSeasonXP(const FString& PlayerID, int32 Amount);

	/** Check whether a player owns the premium pass. */
	UFUNCTION(BlueprintPure, Category = "UW Season|Progress")
	bool HasPremiumPass(const FString& PlayerID) const;

	/** Grant the premium pass to a player (unlocks premium rewards for all reached tiers). */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Progress")
	void GrantPremiumPass(const FString& PlayerID);

	// ========== Rewards ==========

	/** Get all rewards the player has unlocked but not yet claimed. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Rewards")
	TArray<FUWSeasonReward> GetUnclaimedRewards(const FString& PlayerID) const;

	/** Claim a specific reward. Returns true on success. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Rewards")
	bool ClaimReward(const FString& PlayerID, int32 Tier, EUWSeasonRewardTrack Track);

	/** Check if a specific reward has already been claimed. */
	UFUNCTION(BlueprintPure, Category = "UW Season|Rewards")
	bool HasClaimedReward(const FString& PlayerID, int32 Tier, EUWSeasonRewardTrack Track) const;

	/** Get all rewards defined for a specific tier (both tracks). */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Rewards")
	TArray<FUWSeasonReward> GetRewardsForTier(int32 Tier) const;

	// ========== Challenges ==========

	/** Get all currently active challenges with progress for the given player. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Challenges")
	TArray<FUWSeasonChallengeProgress> GetActiveChallenges(const FString& PlayerID) const;

	/** Get current progress count for a specific challenge. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Challenges")
	int32 GetChallengeProgress(const FString& PlayerID, FName ChallengeID) const;

	/** Increment challenge progress by ProgressDelta. May trigger challenge completion and XP grant. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Challenges")
	void UpdateChallengeProgress(const FString& PlayerID, FName ChallengeID, int32 ProgressDelta);

	// ========== Passive XP ==========

	/** XP granted per minute of gameplay (default 10). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Season|Config", meta = (ClampMin = "0"))
	float PassiveXPRate = 10.0f;

	/** Accumulate passive XP for a player based on elapsed time. Called internally by the timer. */
	UFUNCTION(BlueprintCallable, Category = "UW Season|Progress")
	void AccumulatePassiveXP(const FString& PlayerID, float DeltaTime);

	// ========== Events / Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Season|Events")
	FUWOnSeasonTierUp OnTierUp;

	UPROPERTY(BlueprintAssignable, Category = "UW Season|Events")
	FUWOnSeasonChallengeCompleted OnChallengeCompleted;

	UPROPERTY(BlueprintAssignable, Category = "UW Season|Events")
	FUWOnSeasonRewardClaimed OnRewardClaimed;

	UPROPERTY(BlueprintAssignable, Category = "UW Season|Events")
	FUWOnSeasonEnded OnSeasonEnded;

	UPROPERTY(BlueprintAssignable, Category = "UW Season|Events")
	FUWOnSeasonPremiumUnlocked OnPremiumUnlocked;

protected:
	// --- Internal state ---

	/** The currently registered season definition. */
	UPROPERTY()
	FUWSeasonDefinition ActiveSeason;

	/** Whether any season has been registered. */
	UPROPERTY()
	bool bHasActiveSeason = false;

	/** Per-player progress keyed by player ID string. */
	UPROPERTY()
	TMap<FString, FUWPlayerSeasonProgress> PlayerProgress;

	/** Timer handle for passive XP accumulation. */
	FTimerHandle PassiveXPTimerHandle;

	/** Timer handle for season status checks. */
	FTimerHandle SeasonCheckTimerHandle;

	/** Whether the season-ended event has already been broadcast for the active season. */
	bool bSeasonEndBroadcast = false;

	// --- Internal helpers ---

	/** Get or create a progress entry for a player. */
	FUWPlayerSeasonProgress& GetOrCreateProgress(const FString& PlayerID);

	/** Read-only progress lookup. Returns nullptr if the player has no progress. */
	const FUWPlayerSeasonProgress* FindProgress(const FString& PlayerID) const;

	/** Build the reward claim key string from tier and track. */
	static FString MakeClaimKey(int32 Tier, EUWSeasonRewardTrack Track);

	/** Tick passive XP for the local player. */
	void TickPassiveXP();

	/** Periodic check for season end. */
	void CheckSeasonStatus();

	/** Helper: get local player ID string. */
	FString GetLocalPlayerID() const;

	// --- Save / Load ---

	void LoadSeasonProgress();
	void SaveSeasonProgress();

	/** Save slot name. */
	static const FString SaveSlotName;
};
