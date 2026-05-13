// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/IUWModuleSaveable.h"
#include "Jobs/UWJobDefinition.h"
#include "UWJobSubsystem.generated.h"

class UUWJobDefinition;

/**
 * History entry for a completed shift.  Append-only ledger driving career
 * progression, achievements, and back-office UI.
 */
USTRUCT(BlueprintType)
struct UWGAMEPLAY_API FUWJobRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "UW Job|Record")
	FName JobID;

	UPROPERTY(BlueprintReadOnly, Category = "UW Job|Record")
	FDateTime CompletedAt;

	UPROPERTY(BlueprintReadOnly, Category = "UW Job|Record")
	int64 PaymentReceived = 0;

	UPROPERTY(BlueprintReadOnly, Category = "UW Job|Record")
	float XPReceived = 0.f;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnShiftStarted, UUWJobDefinition*, Job);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWOnShiftComplete, int64, PaymentReceived, float, XPReceived);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnPromotionUnlocked, UUWJobDefinition*, NewJob);

/**
 * Non-dynamic global delegate fired when a job paycheck is credited to a
 * player.  Lives in UWJobSubsystem until FUWCoreDelegates gains a permanent
 * slot for paycheck events.
 *
 *   PlayerId   — opaque per-player ownership marker (UWGetOwnershipId form)
 *   JobTag     — FName of the job that paid (UUWJobDefinition::JobID)
 *   Amount     — currency amount credited (PaycheckAmount)
 */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnPaycheckPaid, FString /*PlayerId*/, FName /*JobTag*/, int32 /*Amount*/);

/**
 * UWJobSubsystem — Owner-side career and shift state machine.
 *
 * Stores per-player current-job state (CurrentJob, ShiftStartTime,
 * CompletedShiftsCount) on the server and replicates owner-only fields back to
 * the local client for UI.
 *
 * Persistence: implements IUWModuleSaveable so career progression survives
 * sessions.
 *
 * Cross-module bridges:
 *   - Currency:  resolved at runtime via UUWEconomySubsystem (UWProgression)
 *   - XP:        applied to UWLevelingComponent on the player's pawn if present
 *   - Quests:    JobTaskQuestIDs are forwarded to UWQuestSubsystem if available
 *
 * All bridges are looked up lazily so the UWGameplay module does not gain new
 * compile-time dependencies.
 */
UCLASS()
class UWGAMEPLAY_API UUWJobSubsystem : public UGameInstanceSubsystem, public IUWModuleSaveable
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== IUWModuleSaveable ==========
	virtual FName GetSaveKey() const override { return FName("Job"); }
	virtual void WriteSaveData(FMemoryWriter& Ar) override;
	virtual void ReadSaveData(FMemoryReader& Ar) override;

	// ========== Replicated state (owning client only) ==========

	/**
	 * Currently-active job for the local player.  Soft pointer because the
	 * job asset may be unloaded between shifts.
	 *
	 * NOTE: Subsystems do not replicate.  This field is server-authoritative
	 * within a single instance.  In a dedicated-server build the server holds
	 * truth; in a shared-mode build the host holds truth.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "UW Job|State")
	TSoftObjectPtr<UUWJobDefinition> CurrentJob;

	UPROPERTY(BlueprintReadOnly, Category = "UW Job|State")
	FDateTime ShiftStartTime;

	UPROPERTY(BlueprintReadOnly, Category = "UW Job|State")
	int32 CompletedShiftsCount = 0;

	/** Append-only history of shifts. */
	UPROPERTY(BlueprintReadOnly, Category = "UW Job|State")
	TArray<FUWJobRecord> CareerHistory;

	// ========== Operations ==========

	/**
	 * Start a shift for a job.  Does eligibility check (PrerequisiteJobs) and
	 * sets ShiftStartTime to UtcNow.  No-op if a shift is already in progress.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Job|Shift")
	bool StartShift(UUWJobDefinition* Job);

	/**
	 * End the current shift.  Validates that ShiftDurationMinutes has elapsed.
	 * On success: pays the player via Economy, grants XP via Leveling,
	 * records FUWJobRecord, increments CompletedShiftsCount, fires delegates.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Job|Shift")
	bool EndShift();

	/** Seconds remaining until the current shift can be ended.  0 when ready. */
	UFUNCTION(BlueprintPure, Category = "UW Job|Shift")
	float GetTimeRemaining() const;

	/**
	 * Whether the player has at least one completed shift for every prerequisite job.
	 */
	UFUNCTION(BlueprintPure, Category = "UW Job|Eligibility")
	bool IsEligibleForJob(UUWJobDefinition* Job) const;

	// ========== Delegates ==========

	UPROPERTY(BlueprintAssignable, Category = "UW Job|Events")
	FUWOnShiftStarted OnShiftStarted;

	UPROPERTY(BlueprintAssignable, Category = "UW Job|Events")
	FUWOnShiftComplete OnShiftComplete;

	UPROPERTY(BlueprintAssignable, Category = "UW Job|Events")
	FUWOnPromotionUnlocked OnPromotionUnlocked;

	/**
	 * Static native delegate fired immediately after a paycheck is credited.
	 * Subscribed to by analytics / achievement components that should NOT
	 * round-trip through Blueprint.  Lives statically so listeners can bind
	 * before any UUWJobSubsystem instance exists.
	 */
	static FOnPaycheckPaid& GetOnPaycheckPaidDelegate() { return OnPaycheckPaid; }

protected:
	static FOnPaycheckPaid OnPaycheckPaid;

	/** Set of FName JobIDs the player has completed at least once.  Drives PrerequisiteJobs check. */
	UPROPERTY()
	TSet<FName> CompletedJobIDs;

	/** Apply the paycheck via UWEconomySubsystem (resolved by class name to avoid hard dep). */
	void ApplyPaycheck(const UUWJobDefinition& Job);

	/** Apply the XP reward via UWLevelingComponent on the local player pawn. */
	void ApplyXPReward(const UUWJobDefinition& Job);

	/** Dispatch JobTaskQuestIDs through UWQuestSubsystem if available. */
	void DispatchJobTasks(const UUWJobDefinition& Job);
};
