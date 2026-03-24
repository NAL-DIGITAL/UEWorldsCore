// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "Tutorial/UWTutorialTypes.h"
#include "Core/UWGameplayMessageSubsystem.h"
#include "UWTutorialSubsystem.generated.h"

class APlayerController;
class AUWHintVolume;

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTutorialStartedDelegate, FName, SequenceID, APlayerController*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWStepCompletedDelegate, FName, SequenceID, FName, StepID, APlayerController*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTutorialCompletedDelegate, FName, SequenceID, APlayerController*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWStepChangedDelegate, FName, SequenceID, const FUWTutorialStep&, NewStep, APlayerController*, Player);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWTutorialSkippedDelegate, FName, SequenceID, APlayerController*, Player);

/**
 * UWTutorialSubsystem — Manages tutorial sequences and tracks per-player progress.
 *
 * Lifetime: UGameInstanceSubsystem — survives level transitions.
 *
 * Register tutorial sequences with RegisterSequence(), then start them with
 * StartTutorial(). The subsystem monitors step completion conditions each tick
 * and automatically advances through the sequence.
 *
 * Completion data is persisted per-player via SaveProgress/LoadProgress.
 *
 * Works with UWHintVolume for zone-based hints and listens to
 * UUWGameplayMessageSubsystem for event-driven conditions (kills, abilities, etc.).
 */
UCLASS()
class UWGAMEPLAY_API UUWTutorialSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// FTickableGameObject interface
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return true; }
	virtual bool IsTickableWhenPaused() const override { return false; }

	// ========== Sequence Registration ==========

	/** Register a tutorial sequence. Ignored if SequenceID already registered. */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Registration")
	void RegisterSequence(const FUWTutorialSequenceData& Sequence);

	/** Remove a registered sequence. Aborts any active players on it. */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Registration")
	void UnregisterSequence(FName SequenceID);

	/** Get all registered sequence IDs */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Registration")
	TArray<FName> GetAllSequences() const;

	/** Get a registered sequence by ID. Returns false if not found. */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Registration")
	bool GetSequence(FName SequenceID, FUWTutorialSequenceData& OutSequence) const;

	// ========== Tutorial Control ==========

	/** Start a tutorial sequence for a player. Returns false if sequence not found or already active. */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Control")
	bool StartTutorial(FName SequenceID, APlayerController* Player);

	/** Skip the current tutorial for a player. Marks it as Skipped. */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Control")
	void SkipTutorial(APlayerController* Player);

	/** Force-advance to the next step. Useful for debugging or scripted progression. */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Control")
	void AdvanceStep(APlayerController* Player);

	// ========== Queries ==========

	/** Get the current step for a player. Returns null if no tutorial is active. */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Query")
	bool GetCurrentStep(APlayerController* Player, FUWTutorialStep& OutStep) const;

	/** Get the active tutorial state for a player. Returns false if no tutorial is active. */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Query")
	bool GetActiveTutorialState(APlayerController* Player, FUWActiveTutorialState& OutState) const;

	/** Get the tutorial state for a specific sequence and player */
	UFUNCTION(BlueprintPure, Category = "UW Tutorial|Query")
	EUWTutorialState GetTutorialState(APlayerController* Player, FName SequenceID) const;

	/** Has the player completed this tutorial? */
	UFUNCTION(BlueprintPure, Category = "UW Tutorial|Query")
	bool IsTutorialComplete(APlayerController* Player, FName SequenceID) const;

	// ========== Persistence ==========

	/** Save tutorial progress for a player to the save game slot */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Save")
	void SaveProgress(APlayerController* Player);

	/** Load tutorial progress for a player from the save game slot */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Save")
	void LoadProgress(APlayerController* Player);

	// ========== Events ==========

	/** Fired when a tutorial starts for a player */
	UPROPERTY(BlueprintAssignable, Category = "UW Tutorial|Events")
	FUWTutorialStartedDelegate OnTutorialStarted;

	/** Fired when a tutorial step is completed */
	UPROPERTY(BlueprintAssignable, Category = "UW Tutorial|Events")
	FUWStepCompletedDelegate OnStepCompleted;

	/** Fired when a tutorial sequence is fully completed */
	UPROPERTY(BlueprintAssignable, Category = "UW Tutorial|Events")
	FUWTutorialCompletedDelegate OnTutorialCompleted;

	/** Fired when the active step changes (new step begins) */
	UPROPERTY(BlueprintAssignable, Category = "UW Tutorial|Events")
	FUWStepChangedDelegate OnStepChanged;

	/** Fired when a tutorial is skipped */
	UPROPERTY(BlueprintAssignable, Category = "UW Tutorial|Events")
	FUWTutorialSkippedDelegate OnTutorialSkipped;

	// ========== Notification from external systems ==========

	/**
	 * Notify the subsystem that a player interacted with an actor.
	 * Used to check InteractWith conditions without polling.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Notify")
	void NotifyInteraction(APlayerController* Player, AActor* InteractedActor);

	/**
	 * Notify the subsystem that a player collected an item/pickup.
	 * Used to check CollectItem conditions.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Notify")
	void NotifyItemCollected(APlayerController* Player, AActor* ItemActor);

	/**
	 * Notify the subsystem that a player entered a UWHintVolume zone.
	 * Used to check EnterZone conditions.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Tutorial|Notify")
	void NotifyZoneEntered(APlayerController* Player, AUWHintVolume* Zone);

private:
	/** Registered tutorial sequences keyed by SequenceID */
	TMap<FName, FUWTutorialSequenceData> RegisteredSequences;

	/** Active tutorial per player, keyed by player key string */
	TMap<FString, FUWActiveTutorialState> ActiveTutorials;

	/** Completed tutorial IDs per player, keyed by player key string */
	TMap<FString, TSet<FName>> CompletedTutorials;

	/** Skipped tutorial IDs per player, keyed by player key string */
	TMap<FString, TSet<FName>> SkippedTutorials;

	/** Message listener handles (registered on GameplayMessageSubsystem) */
	TArray<FUWMessageListenerHandle> MessageListenerHandles;

	/** Player controllers that had an interaction this frame (for InteractWith) */
	TMap<FString, TWeakObjectPtr<AActor>> PendingInteractions;

	/** Player controllers that collected an item this frame (for CollectItem) */
	TMap<FString, TWeakObjectPtr<AActor>> PendingItemCollections;

	/** Player controllers that entered a zone this frame (for EnterZone) */
	TMap<FString, TWeakObjectPtr<AUWHintVolume>> PendingZoneEntries;

	/** Map of player key → PlayerController weak ref for reverse lookup */
	TMap<FString, TWeakObjectPtr<APlayerController>> PlayerControllerMap;

	// --- Internal Helpers ---

	/** Get a stable string key for a player controller */
	static FString GetPlayerKey(APlayerController* PC);

	/** Cache a player controller mapping */
	void CachePlayerController(APlayerController* PC);

	/** Check if the current step's condition is met for a player */
	bool CheckStepCondition(APlayerController* Player, const FUWTutorialStep& Step, const FUWActiveTutorialState& State) const;

	/** Complete the current step and advance to the next one (or finish the sequence) */
	void CompleteCurrentStep(const FString& PlayerKey, APlayerController* Player);

	/** Mark a tutorial as completed for a player */
	void MarkCompleted(const FString& PlayerKey, FName SequenceID);

	/** Mark a tutorial as skipped for a player */
	void MarkSkipped(const FString& PlayerKey, FName SequenceID);

	/** Set up gameplay message listeners for event-driven conditions */
	void RegisterMessageListeners();

	/** Remove all gameplay message listeners */
	void UnregisterMessageListeners();

	/** Handle a gameplay message that may fulfill a CustomTag condition */
	void OnGameplayMessage(FGameplayTag Channel, const FUWGameplayMessage& Message);

	/** Get the save file path for a player's tutorial progress */
	FString GetSaveFilePath(const FString& PlayerKey) const;
};
