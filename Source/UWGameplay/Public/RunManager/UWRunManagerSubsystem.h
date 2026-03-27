// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RunManager/UWRunTypes.h"
#include "UWRunManagerSubsystem.generated.h"

class UAbilitySystemComponent;

// ============================================================================
// Delegates
// ============================================================================

/** Fired whenever the run state machine transitions. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWRunStateChangedDelegate, EUWRunState, OldState, EUWRunState, NewState);

/** Fired when a new room starts. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWRoomStartedDelegate, int32, RoomIndex, bool, bIsBoss);

/** Fired when perk options have been generated for the player to choose from. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPerkOptionsGeneratedDelegate, const TArray<FUWPerkOption>&, Options);

/** Fired when the player selects a perk. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPerkSelectedDelegate, const FUWPerkOption&, SelectedPerk);

/** Fired when a run ends (success or failure). Contains final stats. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWRunCompletedDelegate, const FUWRunStats&, FinalStats);

/** Fired when the difficulty multiplier changes (per-room). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWDifficultyChangedDelegate, float, NewMultiplier);

/** Fired when meta-progression data changes (after run summary). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWMetaProgressionUpdatedDelegate, const FUWMetaProgression&, MetaProgress);

// ============================================================================
// UWRunManagerSubsystem
// ============================================================================

/**
 * Orchestrates a roguelike run lifecycle.
 *
 * Manages the state machine: Lobby -> Running -> PerkSelect -> BossRoom -> Extraction/Death -> Summary.
 * Uses seeded RNG for deterministic perk selection, tracks run stats, applies GAS perk effects,
 * and persists meta-progression to a save slot between runs.
 *
 * Lives as a UWorldSubsystem so it is scoped to the active game world and automatically
 * cleaned up on level transitions.
 *
 * Typical usage:
 *   1. Configure a FUWRunConfig (rooms, boss interval, perk pool, seed)
 *   2. Call StartRun() to begin
 *   3. Game code calls CompleteRoom() when a room is cleared
 *   4. Player selects perk via SelectPerk()
 *   5. Loop until final room or death
 *   6. EndRun() triggers summary and meta-progression save
 */
UCLASS()
class UWGAMEPLAY_API UUWRunManagerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// ====================================================================
	// Lifecycle
	// ====================================================================

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// ====================================================================
	// Run Control
	// ====================================================================

	/**
	 * Start a new run with the given configuration.
	 * Initializes the seeded RNG, resets stats, and transitions to Running state.
	 * Loads meta-progression from the save slot if not already loaded.
	 *
	 * @param Config  Run configuration (rooms, difficulty, perk pool, seed).
	 * @return True if the run started successfully.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run")
	bool StartRun(const FUWRunConfig& Config);

	/**
	 * Called by game code when the current room is cleared.
	 * Increments stats, checks for boss/extraction, and transitions
	 * to PerkSelect (or BossRoom, Extraction).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run")
	void CompleteRoom();

	/**
	 * Manually advance to the next room without going through PerkSelect.
	 * Useful for boss rooms or when perk selection is skipped.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run")
	void AdvanceToNextRoom();

	/**
	 * Generate perk options from the pool using seeded RNG.
	 * Fires OnPerkOptionsGenerated with the generated options.
	 * Options are also cached in CurrentPerkOptions for UI binding.
	 *
	 * @return The generated perk options.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run")
	TArray<FUWPerkOption> GeneratePerkOptions();

	/**
	 * Select a perk by index from the current options.
	 * Applies the perk's GAS effect to the player's ASC, records it in stats,
	 * and transitions to the next room.
	 *
	 * @param OptionIndex  Index into the last generated perk options array.
	 * @return True if the perk was applied successfully.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run")
	bool SelectPerk(int32 OptionIndex);

	/**
	 * Called when the player dies. Transitions to Death state and
	 * calculates partial rewards.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run")
	void OnPlayerDeath();

	/**
	 * Called when the player successfully extracts (completed all rooms).
	 * Transitions to Extraction state with bonus rewards.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run")
	void ExtractFromRun();

	/**
	 * End the current run. Calculates final meta-progression rewards,
	 * updates and saves meta-progression, and transitions to Summary.
	 * Can be called from either Death or Extraction states.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run")
	void EndRun();

	/**
	 * Abandon the current run and return to None state.
	 * Does NOT award meta-progression. Use for quit/disconnect.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run")
	void AbandonRun();

	// ====================================================================
	// Stat Tracking (called by external game systems)
	// ====================================================================

	/** Increment the enemy kill counter. */
	UFUNCTION(BlueprintCallable, Category = "UW|Run|Stats")
	void RecordEnemyKill(int32 Count = 1);

	/** Add to the damage dealt counter. */
	UFUNCTION(BlueprintCallable, Category = "UW|Run|Stats")
	void RecordDamageDealt(float Amount);

	/** Add to the damage taken counter. */
	UFUNCTION(BlueprintCallable, Category = "UW|Run|Stats")
	void RecordDamageTaken(float Amount);

	// ====================================================================
	// Queries
	// ====================================================================

	/** Get the current run state. */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	EUWRunState GetCurrentState() const { return CurrentState; }

	/** Get the current room index (1-based). */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	int32 GetCurrentRoom() const { return CurrentRoom; }

	/** Get the current difficulty multiplier. */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	float GetDifficultyMultiplier() const;

	/** Get the active run configuration. Only valid during a run. */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	const FUWRunConfig& GetActiveConfig() const { return ActiveConfig; }

	/** Get the current run statistics. */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	const FUWRunStats& GetCurrentStats() const { return CurrentStats; }

	/** Get the meta-progression data. */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	const FUWMetaProgression& GetMetaProgression() const { return MetaProgress; }

	/** Get the last generated perk options (for UI binding). */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	const TArray<FUWPerkOption>& GetCurrentPerkOptions() const { return CurrentPerkOptions; }

	/** Check if a run is currently active (any state except None and Summary). */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	bool IsRunActive() const;

	/** Check if the current room is a boss room. */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	bool IsCurrentRoomBoss() const;

	/** Get the run seed (for sharing / replay). */
	UFUNCTION(BlueprintPure, Category = "UW|Run")
	int32 GetRunSeed() const { return CurrentStats.RunSeed; }

	// ====================================================================
	// Meta-Progression
	// ====================================================================

	/** Save meta-progression to the configured save slot. */
	UFUNCTION(BlueprintCallable, Category = "UW|Run|Meta")
	bool SaveMetaProgression();

	/** Load meta-progression from the configured save slot. */
	UFUNCTION(BlueprintCallable, Category = "UW|Run|Meta")
	bool LoadMetaProgression();

	/**
	 * Unlock a perk for future runs (adds to UnlockedPerks).
	 * Costs meta-currency if Cost > 0.
	 *
	 * @param PerkID  The perk to unlock.
	 * @param Cost    Meta-currency cost (0 = free).
	 * @return True if successfully unlocked.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run|Meta")
	bool UnlockPerk(FName PerkID, int32 Cost = 0);

	/**
	 * Purchase or upgrade a permanent upgrade.
	 *
	 * @param UpgradeID  Unique upgrade identifier.
	 * @param Cost       Meta-currency cost for this level.
	 * @return True if the upgrade was purchased.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Run|Meta")
	bool PurchaseUpgrade(FName UpgradeID, int32 Cost);

	/** Check if a perk is unlocked in meta-progression. */
	UFUNCTION(BlueprintPure, Category = "UW|Run|Meta")
	bool IsPerkUnlocked(FName PerkID) const;

	/** Get the current level of a permanent upgrade (0 = not purchased). */
	UFUNCTION(BlueprintPure, Category = "UW|Run|Meta")
	int32 GetUpgradeLevel(FName UpgradeID) const;

	/** Reset all meta-progression data (for testing or prestige systems). */
	UFUNCTION(BlueprintCallable, Category = "UW|Run|Meta")
	void ResetMetaProgression();

	// ====================================================================
	// Delegates
	// ====================================================================

	/** Fired when the run state changes. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Run|Events")
	FUWRunStateChangedDelegate OnRunStateChanged;

	/** Fired when a new room starts. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Run|Events")
	FUWRoomStartedDelegate OnRoomStarted;

	/** Fired when perk options are generated. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Run|Events")
	FUWPerkOptionsGeneratedDelegate OnPerkOptionsGenerated;

	/** Fired when a perk is selected. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Run|Events")
	FUWPerkSelectedDelegate OnPerkSelected;

	/** Fired when the run ends (success or failure). */
	UPROPERTY(BlueprintAssignable, Category = "UW|Run|Events")
	FUWRunCompletedDelegate OnRunCompleted;

	/** Fired when difficulty changes. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Run|Events")
	FUWDifficultyChangedDelegate OnDifficultyChanged;

	/** Fired when meta-progression is updated. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Run|Events")
	FUWMetaProgressionUpdatedDelegate OnMetaProgressionUpdated;

private:
	// ====================================================================
	// State
	// ====================================================================

	/** Current state of the run state machine. */
	EUWRunState CurrentState = EUWRunState::None;

	/** Active run configuration. */
	FUWRunConfig ActiveConfig;

	/** Current run statistics. */
	FUWRunStats CurrentStats;

	/** Meta-progression (persists across runs). */
	FUWMetaProgression MetaProgress;

	/** Current room index (1-based). 0 = not in a run. */
	int32 CurrentRoom = 0;

	/** Seeded random stream for deterministic perk selection and world gen. */
	FRandomStream RunRandom;

	/** Cached perk options for the current perk selection phase. */
	UPROPERTY()
	TArray<FUWPerkOption> CurrentPerkOptions;

	/** Timestamp when the run started (for duration tracking). */
	double RunStartTime = 0.0;

	/** Whether meta-progression has been loaded from disk. */
	bool bMetaLoaded = false;

	/** Name of the active meta-progression save slot. */
	FName ActiveSaveSlot;

	// ====================================================================
	// Internal Helpers
	// ====================================================================

	/** Transition the state machine. Validates and fires delegates. */
	void SetRunState(EUWRunState NewState);

	/** Update the difficulty multiplier and fire the delegate. */
	void UpdateDifficulty();

	/** Calculate meta-currency earned for the current run. */
	int32 CalculateRunReward() const;

	/** Update meta-progression records with the current run's results. */
	void ApplyRunToMetaProgression();

	/**
	 * Try to find the local player's AbilitySystemComponent.
	 * Used to apply perk GAS effects.
	 */
	UAbilitySystemComponent* GetLocalPlayerASC() const;

	/**
	 * Apply a perk's GameplayEffect to the player's ASC.
	 * @return True if the effect was applied successfully.
	 */
	bool ApplyPerkEffect(const FUWPerkOption& Perk);

	/** Update run duration from wall clock. */
	void UpdateRunDuration();

	/** Check whether the given room index should be a boss room. */
	bool IsBossRoom(int32 RoomIndex) const;
};
