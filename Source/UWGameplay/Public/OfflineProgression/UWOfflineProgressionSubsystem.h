// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Save/IUWModuleSaveable.h"
#include "UWOfflineProgressionSubsystem.generated.h"

class IUWOfflineTickable;

// ============================================================================
// Delegates
// ============================================================================

/** Fired after all tickables have been fast-forwarded for a player login. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FUWOnOfflineProgressionProcessed,
	const FString&, PlayerID,
	float, ElapsedSeconds);

/** Fired when a logout time is recorded for a player. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FUWOnLogoutRecorded,
	const FString&, PlayerID);

/**
 * UUWOfflineProgressionSubsystem -- Manages idle / offline progression.
 *
 * When a player disconnects, RecordLogout() stores the current UTC time.
 * When the player reconnects, ProcessLogin() calculates the elapsed real-world
 * seconds and calls IUWOfflineTickable::FastForward() on every registered
 * tickable so they can advance their internal state (grow crops, finish
 * crafting recipes, decay pet stats, produce factory output, etc.).
 *
 * Persistence
 * -----------
 * Implements IUWModuleSaveable so that logout times survive game restarts.
 * The UWSaveSubsystem automatically collects/restores our data when the
 * player saves/loads.  The subsystem also writes a lightweight standalone
 * save slot ("UWOfflineProgress") as a backup for crash recovery.
 *
 * Lifetime: UGameInstanceSubsystem -- survives level travel.
 *
 * Usage
 * -----
 *   1.  Components/actors that want offline progression implement
 *       IUWOfflineTickable and call RegisterTickable(this) on BeginPlay.
 *   2.  On player disconnect (e.g., AGameModeBase::Logout), call
 *       RecordLogout(PlayerID).
 *   3.  On player reconnect (e.g., AGameModeBase::PostLogin), call
 *       ProcessLogin(PlayerID).
 *   4.  The subsystem iterates all registered tickables and calls
 *       FastForward(ClampedElapsed) on each.
 *
 * Configuration
 * -------------
 *   - GlobalMaxOfflineSeconds: hard cap across all tickables (default 7 days).
 *   - GlobalTimeMultiplier:    scales elapsed time (e.g., 0.5 = half-speed
 *                               offline, 2.0 = double speed).
 *   - bEnabled:                master switch.
 */
UCLASS()
class UWGAMEPLAY_API UUWOfflineProgressionSubsystem
	: public UGameInstanceSubsystem
	, public IUWModuleSaveable
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ====================================================================
	// Registration
	// ====================================================================

	/**
	 * Register an object that implements IUWOfflineTickable.
	 * Stored as a weak reference -- the subsystem will never prevent GC.
	 *
	 * Safe to call multiple times with the same object (duplicates are ignored).
	 *
	 * @param Tickable  Must implement IUWOfflineTickable; ignored otherwise.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|OfflineProgression")
	void RegisterTickable(UObject* Tickable);

	/**
	 * Unregister a previously registered tickable.
	 * Also happens automatically when the object is garbage-collected.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|OfflineProgression")
	void UnregisterTickable(UObject* Tickable);

	/** Get the number of currently registered (and still alive) tickables. */
	UFUNCTION(BlueprintPure, Category = "UW|OfflineProgression")
	int32 GetRegisteredTickableCount() const;

	// ====================================================================
	// Logout / Login Flow
	// ====================================================================

	/**
	 * Record the current UTC time as the logout moment for a player.
	 * Call this when a player disconnects (GameMode::Logout, session end, etc.).
	 *
	 * @param PlayerID  Unique player identifier (platform UID, EOS ProductUserId, etc.).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|OfflineProgression")
	void RecordLogout(const FString& PlayerID);

	/**
	 * Process a player login: calculate elapsed offline time and fast-forward
	 * all registered tickables.
	 *
	 * Flow:
	 *   1. Look up LastLogoutTime for PlayerID.
	 *   2. ElapsedSeconds = (UtcNow - LastLogoutTime).GetTotalSeconds()
	 *   3. Apply GlobalTimeMultiplier.
	 *   4. Clamp to GlobalMaxOfflineSeconds.
	 *   5. For each registered tickable:
	 *        a. PerObjectCap = IUWOfflineTickable::GetMaxOfflineSeconds()
	 *        b. Call FastForward(Min(ElapsedSeconds, PerObjectCap))
	 *   6. Update LastLogoutTime to UtcNow (so the next session starts clean).
	 *   7. Broadcast OnOfflineProgressionProcessed.
	 *
	 * If no logout time exists for this player (first login), this is a no-op.
	 *
	 * @param PlayerID  Unique player identifier.
	 * @return The clamped elapsed seconds that were applied, or 0 if no-op.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|OfflineProgression")
	float ProcessLogin(const FString& PlayerID);

	/**
	 * Check if we have a recorded logout time for a player.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|OfflineProgression")
	bool HasLogoutTime(const FString& PlayerID) const;

	/**
	 * Get the elapsed seconds since a player's last logout, without processing.
	 * Returns 0 if no logout time is recorded.
	 */
	UFUNCTION(BlueprintPure, Category = "UW|OfflineProgression")
	float GetElapsedSinceLogout(const FString& PlayerID) const;

	/**
	 * Clear the recorded logout time for a player.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|OfflineProgression")
	void ClearLogoutTime(const FString& PlayerID);

	/**
	 * Clear all recorded logout times.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|OfflineProgression")
	void ClearAllLogoutTimes();

	// ====================================================================
	// Persistence
	// ====================================================================

	/** Persist logout times to the standalone save slot (crash recovery). */
	UFUNCTION(BlueprintCallable, Category = "UW|OfflineProgression")
	void SaveOfflineTimes();

	/** Load logout times from the standalone save slot. */
	UFUNCTION(BlueprintCallable, Category = "UW|OfflineProgression")
	void LoadOfflineTimes();

	// ====================================================================
	// IUWModuleSaveable
	// ====================================================================

	virtual FName GetSaveKey() const override;
	virtual void WriteSaveData(FMemoryWriter& Ar) override;
	virtual void ReadSaveData(FMemoryReader& Ar) override;

	// ====================================================================
	// Configuration
	// ====================================================================

	/**
	 * Master switch.  When false, ProcessLogin() is a no-op and RecordLogout()
	 * still records times (so re-enabling picks up the full offline duration).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|OfflineProgression|Config")
	bool bEnabled = true;

	/**
	 * Global hard cap on offline seconds, regardless of per-tickable caps.
	 * Default: 604800 (7 days).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|OfflineProgression|Config",
		meta = (ClampMin = "0", UIMin = "0"))
	float GlobalMaxOfflineSeconds = 604800.0f;

	/**
	 * Multiplier applied to the raw elapsed seconds before clamping.
	 * Use < 1.0 to slow offline progression, > 1.0 to accelerate it.
	 * Default: 1.0 (real-time).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "UW|OfflineProgression|Config",
		meta = (ClampMin = "0", UIMin = "0"))
	float GlobalTimeMultiplier = 1.0f;

	// ====================================================================
	// Events
	// ====================================================================

	/** Broadcast after all tickables have been fast-forwarded for a player. */
	UPROPERTY(BlueprintAssignable, Category = "UW|OfflineProgression|Events")
	FUWOnOfflineProgressionProcessed OnOfflineProgressionProcessed;

	/** Broadcast when a logout time is recorded. */
	UPROPERTY(BlueprintAssignable, Category = "UW|OfflineProgression|Events")
	FUWOnLogoutRecorded OnLogoutRecorded;

private:
	// ====================================================================
	// Internal State
	// ====================================================================

	/**
	 * Registered tickable objects, stored as weak references.
	 * Stale (GC'd) entries are pruned lazily during iteration.
	 */
	TArray<TWeakObjectPtr<UObject>> RegisteredTickables;

	/**
	 * Last recorded logout time per player, keyed by PlayerID.
	 * Persisted via IUWModuleSaveable and the standalone save slot.
	 */
	TMap<FString, FDateTime> LastLogoutTimes;

	/** Save slot name for standalone persistence (crash recovery). */
	static const FString OfflineSaveSlotName;

	// ====================================================================
	// Internal Helpers
	// ====================================================================

	/**
	 * Remove stale (GC'd) entries from RegisteredTickables.
	 * Called automatically before iterating the array.
	 */
	void PruneStaleTickables();

	/**
	 * Serialize/deserialize the LastLogoutTimes map to/from an FArchive.
	 * Used by both IUWModuleSaveable and the standalone save slot.
	 */
	void SerializeLogoutTimes(FArchive& Ar);
};
