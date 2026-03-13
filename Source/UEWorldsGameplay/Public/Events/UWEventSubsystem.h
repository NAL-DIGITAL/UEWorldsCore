// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWEventTypes.h"
#include "UWEventSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEventStarted, const FString&, EventID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEventEnded, const FString&, EventID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEventJoined, const FString&, EventID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnChallengeCompleted, const FString&, EventID, FName, ChallengeID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnTierReached, const FString&, EventID, int32, TierNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnRewardClaimed, const FString&, EventID, FName, RewardID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnChallengeProgress, const FString&, EventID, FName, ChallengeID, int32, NewProgress);

/**
 * UWEventSubsystem - Manages world events like RecRoom
 * Supports scheduled events, challenges, rewards, and leaderboards
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWEventSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// --- Event Discovery ---

	// Get all active events
	UFUNCTION(BlueprintCallable, Category = "Events")
	TArray<FUWEventSummary> GetActiveEvents() const;

	// Get upcoming events
	UFUNCTION(BlueprintCallable, Category = "Events")
	TArray<FUWEventSummary> GetUpcomingEvents(int32 MaxCount = 10) const;

	// Get featured events
	UFUNCTION(BlueprintCallable, Category = "Events")
	TArray<FUWEventSummary> GetFeaturedEvents() const;

	// Get community events
	UFUNCTION(BlueprintCallable, Category = "Events")
	TArray<FUWEventSummary> GetCommunityEvents() const;

	// Get event by ID
	UFUNCTION(BlueprintCallable, Category = "Events")
	bool GetEvent(const FString& EventID, FUWEventDefinition& OutEvent) const;

	// Get events for a specific world
	UFUNCTION(BlueprintCallable, Category = "Events")
	TArray<FUWEventSummary> GetEventsForWorld(const FString& WorldID) const;

	// --- Participation ---

	// Join an event
	UFUNCTION(BlueprintCallable, Category = "Events")
	bool JoinEvent(const FString& EventID);

	// Leave an event
	UFUNCTION(BlueprintCallable, Category = "Events")
	bool LeaveEvent(const FString& EventID);

	// Is participating in event
	UFUNCTION(BlueprintPure, Category = "Events")
	bool IsParticipating(const FString& EventID) const;

	// Get participation data
	UFUNCTION(BlueprintCallable, Category = "Events")
	bool GetParticipation(const FString& EventID, FUWEventParticipation& OutData) const;

	// Get all active participations
	UFUNCTION(BlueprintCallable, Category = "Events")
	TArray<FUWEventParticipation> GetAllParticipations() const;

	// --- Challenge Progress ---

	// Get challenge progress
	UFUNCTION(BlueprintCallable, Category = "Events")
	bool GetChallengeProgress(const FString& EventID, FName ChallengeID, FUWChallengeProgressData& OutProgress) const;

	// Update challenge progress (called by game systems)
	UFUNCTION(BlueprintCallable, Category = "Events")
	void UpdateChallengeProgress(const FString& EventID, FName ChallengeID, int32 ProgressDelta);

	// Set challenge progress to specific value
	UFUNCTION(BlueprintCallable, Category = "Events")
	void SetChallengeProgress(const FString& EventID, FName ChallengeID, int32 NewProgress);

	// Complete a challenge manually
	UFUNCTION(BlueprintCallable, Category = "Events")
	void CompleteChallenge(const FString& EventID, FName ChallengeID);

	// --- Auto Progress Updates ---

	// Called when player enters a world
	UFUNCTION(BlueprintCallable, Category = "Events")
	void OnWorldEntered(const FString& WorldID);

	// Called when player scores points
	UFUNCTION(BlueprintCallable, Category = "Events")
	void OnScoreEarned(const FString& WorldID, int32 Score);

	// Called when player collects an item
	UFUNCTION(BlueprintCallable, Category = "Events")
	void OnItemCollected(const FString& WorldID, FName ItemTag);

	// Called when player interacts with something
	UFUNCTION(BlueprintCallable, Category = "Events")
	void OnInteraction(const FString& WorldID, FName InteractionTag);

	// Called when player meets another player
	UFUNCTION(BlueprintCallable, Category = "Events")
	void OnPlayerMet(const FString& PlayerID);

	// Called when player wins a game
	UFUNCTION(BlueprintCallable, Category = "Events")
	void OnGameWon(const FString& WorldID);

	// --- Rewards ---

	// Get available rewards for event
	UFUNCTION(BlueprintCallable, Category = "Events")
	TArray<FUWEventReward> GetAvailableRewards(const FString& EventID) const;

	// Get claimable rewards (reached tier but not claimed)
	UFUNCTION(BlueprintCallable, Category = "Events")
	TArray<FUWEventReward> GetClaimableRewards(const FString& EventID) const;

	// Claim a reward
	UFUNCTION(BlueprintCallable, Category = "Events")
	bool ClaimReward(const FString& EventID, FName RewardID);

	// Claim all available rewards
	UFUNCTION(BlueprintCallable, Category = "Events")
	int32 ClaimAllRewards(const FString& EventID);

	// Has reward been claimed
	UFUNCTION(BlueprintPure, Category = "Events")
	bool HasClaimedReward(const FString& EventID, FName RewardID) const;

	// --- Leaderboard ---

	// Get event leaderboard
	UFUNCTION(BlueprintCallable, Category = "Events")
	TArray<FUWEventLeaderboardEntry> GetLeaderboard(const FString& EventID, int32 Offset = 0, int32 Count = 50) const;

	// Get player's rank in event
	UFUNCTION(BlueprintCallable, Category = "Events")
	int32 GetPlayerRank(const FString& EventID) const;

	// --- Community Events ---

	// Create a community event
	UFUNCTION(BlueprintCallable, Category = "Events")
	bool CreateCommunityEvent(const FUWEventDefinition& EventDef, FString& OutEventID);

	// Edit community event (creator only)
	UFUNCTION(BlueprintCallable, Category = "Events")
	bool EditCommunityEvent(const FString& EventID, const FUWEventDefinition& EventDef);

	// Cancel community event (creator only)
	UFUNCTION(BlueprintCallable, Category = "Events")
	bool CancelCommunityEvent(const FString& EventID);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Events|Events")
	FOnEventStarted OnEventStarted;

	UPROPERTY(BlueprintAssignable, Category = "Events|Events")
	FOnEventEnded OnEventEnded;

	UPROPERTY(BlueprintAssignable, Category = "Events|Events")
	FOnEventJoined OnEventJoined;

	UPROPERTY(BlueprintAssignable, Category = "Events|Events")
	FOnChallengeCompleted OnChallengeCompleted;

	UPROPERTY(BlueprintAssignable, Category = "Events|Events")
	FOnTierReached OnTierReached;

	UPROPERTY(BlueprintAssignable, Category = "Events|Events")
	FOnRewardClaimed OnRewardClaimed;

	UPROPERTY(BlueprintAssignable, Category = "Events|Events")
	FOnChallengeProgress OnChallengeProgress;

protected:
	// Cached event definitions
	UPROPERTY()
	TMap<FString, FUWEventDefinition> CachedEvents;

	// Player's participations
	UPROPERTY()
	TMap<FString, FUWEventParticipation> Participations;

	// Timer for event status updates
	FTimerHandle EventUpdateTimerHandle;

	// Timer for tracking playtime in events
	FTimerHandle PlaytimeTimerHandle;

	// Current world ID (for tracking)
	FString CurrentWorldID;

	// Initialize default/demo events
	void InitializeDefaultEvents();

	// Check event status updates
	void CheckEventStatuses();

	// Update playtime tracking
	void UpdatePlaytime();

	// Award points for challenge completion
	void AwardChallengePoints(const FString& EventID, const FUWEventChallenge& Challenge);

	// Check if tier was reached and fire events
	void CheckTierProgress(const FString& EventID);

	// Create event summary from definition
	FUWEventSummary CreateEventSummary(const FUWEventDefinition& EventDef) const;

	// Load/Save
	void LoadData();
	void SaveData();

	// Get local player ID
	FString GetLocalPlayerID() const;
};
