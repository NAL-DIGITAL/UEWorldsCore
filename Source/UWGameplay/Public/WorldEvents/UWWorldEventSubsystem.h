// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "WorldEvents/UWWorldEventTypes.h"
#include "UWWorldEventSubsystem.generated.h"

class APlayerController;

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnWorldEventAnnounced, FName, EventID, float, TimeToStart);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnWorldEventStarted, FName, EventID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnWorldEventCompleted, FName, EventID, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnWorldEventFailed, FName, EventID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWOnWorldEventObjectiveUpdated, FName, EventID, FName, ObjectiveID, int32, NewCount);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnWorldEventPlayerJoined, FName, EventID, APlayerController*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnWorldEventPlayerLeft, FName, EventID, APlayerController*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnWorldEventBossSpawned, FName, EventID, AActor*, Boss);

/** Scheduled event entry for auto-scheduling. */
USTRUCT()
struct FUWScheduledEvent
{
	GENERATED_BODY()

	UPROPERTY()
	FName EventID;

	/** Server world-time at which the event should start. */
	UPROPERTY()
	float TriggerTime = 0.0f;
};

/**
 * UWWorldEventSubsystem - Server-authoritative subsystem that manages world events / public quests.
 *
 * Responsibilities:
 * - Register event definitions (data-driven or runtime).
 * - Start / cancel / tick active events.
 * - Track participation zones and auto-join/leave players.
 * - Update shared objective progress.
 * - Spawn boss / invasion actors.
 * - Schedule events on a timer or rotation.
 * - Distribute rewards scaled by contribution.
 *
 * Clients replicate state via game-state or RPC; this subsystem runs on the server only.
 */
UCLASS()
class UWGAMEPLAY_API UUWWorldEventSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	// ========== Subsystem Lifecycle ==========

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Convenience accessor. */
	static UUWWorldEventSubsystem* Get(const UWorld* World);

	// ========== Event Management ==========

	/** Start an event by its registered definition ID. Returns false if already active, on cooldown, or unregistered. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW World Events|Management")
	bool StartEvent(FName EventID);

	/** Cancel a running event — cleans up actors, no rewards. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW World Events|Management")
	void CancelEvent(FName EventID);

	/** Get a copy of all currently active events. */
	UFUNCTION(BlueprintCallable, Category = "UW World Events|Management")
	TArray<FUWActiveWorldEvent> GetActiveEvents() const;

	/** Get the state of a specific event. Returns Pending if unknown. */
	UFUNCTION(BlueprintPure, Category = "UW World Events|Management")
	EUWWorldEventState GetEventState(FName EventID) const;

	/** Is the event currently in Active, Announced, or Completing state? */
	UFUNCTION(BlueprintPure, Category = "UW World Events|Management")
	bool IsEventActive(FName EventID) const;

	// ========== Registration ==========

	/** Register (or overwrite) an event definition. Must be called before StartEvent. */
	UFUNCTION(BlueprintCallable, Category = "UW World Events|Registration")
	void RegisterEventDefinition(const FUWWorldEventDefinition& Definition);

	/** Get all registered definitions. */
	UFUNCTION(BlueprintCallable, Category = "UW World Events|Registration")
	TArray<FUWWorldEventDefinition> GetAllDefinitions() const;

	// ========== Participation ==========

	/** Manually join a player to an event. Returns false if event is not joinable. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW World Events|Participation")
	bool JoinEvent(FName EventID, APlayerController* Player);

	/** Remove a player from an event. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW World Events|Participation")
	void LeaveEvent(FName EventID, APlayerController* Player);

	/** Number of participants currently in the event. */
	UFUNCTION(BlueprintPure, Category = "UW World Events|Participation")
	int32 GetParticipantCount(FName EventID) const;

	/** Is a specific player participating? */
	UFUNCTION(BlueprintPure, Category = "UW World Events|Participation")
	bool IsPlayerParticipating(FName EventID, APlayerController* Player) const;

	// ========== Progress ==========

	/** Add delta to a shared objective's current count. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW World Events|Progress")
	void UpdateObjectiveProgress(FName EventID, FName ObjectiveID, int32 Delta);

	/** Record damage dealt by a player (for contribution scoring). */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW World Events|Progress")
	void AddPlayerContribution(FName EventID, APlayerController* Player, float DamageDealt);

	/** Get current count for an objective. Returns -1 if not found. */
	UFUNCTION(BlueprintPure, Category = "UW World Events|Progress")
	int32 GetObjectiveProgress(FName EventID, FName ObjectiveID) const;

	// ========== Scheduling ==========

	/** Schedule an event to start after a delay. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW World Events|Scheduling")
	void ScheduleEvent(FName EventID, float DelaySeconds);

	/** Set up a rotation: cycle through EventIDs every IntervalSeconds. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "UW World Events|Scheduling")
	void SetEventRotation(const TArray<FName>& EventIDs, float IntervalSeconds);

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW World Events|Delegates")
	FUWOnWorldEventAnnounced OnEventAnnounced;

	UPROPERTY(BlueprintAssignable, Category = "UW World Events|Delegates")
	FUWOnWorldEventStarted OnEventStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW World Events|Delegates")
	FUWOnWorldEventCompleted OnEventCompleted;

	UPROPERTY(BlueprintAssignable, Category = "UW World Events|Delegates")
	FUWOnWorldEventFailed OnEventFailed;

	UPROPERTY(BlueprintAssignable, Category = "UW World Events|Delegates")
	FUWOnWorldEventObjectiveUpdated OnObjectiveUpdated;

	UPROPERTY(BlueprintAssignable, Category = "UW World Events|Delegates")
	FUWOnWorldEventPlayerJoined OnPlayerJoined;

	UPROPERTY(BlueprintAssignable, Category = "UW World Events|Delegates")
	FUWOnWorldEventPlayerLeft OnPlayerLeft;

	UPROPERTY(BlueprintAssignable, Category = "UW World Events|Delegates")
	FUWOnWorldEventBossSpawned OnBossSpawned;

private:
	// ========== Data ==========

	/** Registered definitions keyed by EventID. */
	TMap<FName, FUWWorldEventDefinition> EventDefinitions;

	/** Live events keyed by EventID. */
	TMap<FName, FUWActiveWorldEvent> ActiveEvents;

	/** Per-event cooldown remaining (seconds). */
	TMap<FName, float> EventCooldowns;

	/** One-shot scheduled events. */
	TArray<FUWScheduledEvent> ScheduledEvents;

	/** Rotation list of event IDs. */
	TArray<FName> RotationEventIDs;

	/** Current index into RotationEventIDs. */
	int32 RotationIndex = 0;

	/** Interval for rotation scheduling (seconds). */
	float RotationInterval = 0.0f;

	/** Time accumulator for rotation. */
	float RotationTimer = 0.0f;

	// ========== Tick Helpers ==========

	/** Advance all active event timers, transition states. */
	void TickActiveEvents(float DeltaTime);

	/** Tick cooldowns (decrement). */
	void TickCooldowns(float DeltaTime);

	/** Tick scheduled events — start any whose time has come. */
	void TickScheduledEvents(float CurrentWorldTime);

	/** Tick event rotation. */
	void TickRotation(float DeltaTime);

	/** Check participation zones — auto-join / auto-leave players based on distance. */
	void TickParticipationZones();

	// ========== State Transitions ==========

	/** Move event from Pending to Announced. */
	void AnnounceEvent(FUWActiveWorldEvent& Event);

	/** Move event from Announced to Active — spawn actors, etc. */
	void ActivateEvent(FUWActiveWorldEvent& Event);

	/** Move event to Completing then Completed — distribute rewards. */
	void CompleteEvent(FUWActiveWorldEvent& Event);

	/** Move event to Failed — cleanup, no rewards. */
	void FailEvent(FUWActiveWorldEvent& Event);

	// ========== Spawning ==========

	/** Spawn boss/enemy actors for the event. */
	void SpawnEventActors(FUWActiveWorldEvent& Event);

	/** Destroy all actors spawned by the event. */
	void CleanupEventActors(FUWActiveWorldEvent& Event);

	// ========== Rewards ==========

	/** Distribute rewards to all participants, scaled by contribution. */
	void DistributeRewards(FUWActiveWorldEvent& Event);

	// ========== Utility ==========

	/** Get a stable player-ID string from a controller (PlayerState UniqueId or fallback). */
	static FString GetPlayerID(const APlayerController* PC);

	/** Get player display name from a controller. */
	static FString GetPlayerName(const APlayerController* PC);
};
