// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/SaveGame.h"
#include "Save/UWSaveTypes.h"
#include "UWSaveSubsystem.generated.h"

class UUWSaveGame;

/** Save operation result */
UENUM(BlueprintType)
enum class EUWSaveResult : uint8
{
	Success,
	Failed,
	SlotNotFound,
	InvalidData,
	IOError
};

/** Delegate for save/load completion */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSaveOperationDelegate, FString, SlotName, EUWSaveResult, Result);

/** Delegate for save slot enumeration */
DECLARE_DYNAMIC_DELEGATE_TwoParams(FUWEnumerateSlotsDelegate, const TArray<FUWSaveHeader>&, Headers, bool, bSuccess);

/**
 * Subsystem for managing save/load operations.
 * Handles serialization of game state to/from save files.
 */
UCLASS()
class UEWORLDSCORE_API UUWSaveSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// USubsystem interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// --- Save Operations ---

	/** Save game to slot */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	bool SaveGame(const FString& SlotName, int32 UserIndex = 0);

	/** Save game async */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	void SaveGameAsync(const FString& SlotName, int32 UserIndex = 0);

	/** Load game from slot */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	bool LoadGame(const FString& SlotName, int32 UserIndex = 0);

	/** Load game async */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	void LoadGameAsync(const FString& SlotName, int32 UserIndex = 0);

	/** Delete save slot */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	bool DeleteSave(const FString& SlotName, int32 UserIndex = 0);

	/** Check if save exists */
	UFUNCTION(BlueprintPure, Category = "UW|Save")
	bool DoesSaveExist(const FString& SlotName, int32 UserIndex = 0) const;

	/** Get all save slot headers */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	TArray<FUWSaveHeader> GetAllSaveHeaders(int32 UserIndex = 0);

	// --- Current Save Access ---

	/** Get current save game (null if not loaded) */
	UFUNCTION(BlueprintPure, Category = "UW|Save")
	UUWSaveGame* GetCurrentSave() const { return CurrentSave; }

	/** Create new save game */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	UUWSaveGame* CreateNewSave();

	/** Is a save currently loaded? */
	UFUNCTION(BlueprintPure, Category = "UW|Save")
	bool HasActiveSave() const { return CurrentSave != nullptr; }

	// --- World State ---

	/** Save current world primitives */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	void SaveWorldState();

	/** Load world primitives */
	UFUNCTION(BlueprintCallable, Category = "UW|Save")
	void LoadWorldState();

	// --- Events ---

	/** Called when save completes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Save")
	FUWSaveOperationDelegate OnSaveCompleted;

	/** Called when load completes */
	UPROPERTY(BlueprintAssignable, Category = "UW|Save")
	FUWSaveOperationDelegate OnLoadCompleted;

	// --- Configuration ---

	/** Default save slot prefix */
	UPROPERTY(EditDefaultsOnly, Category = "Save")
	FString SaveSlotPrefix = TEXT("UWSave_");

	/** Maximum number of auto-save slots */
	UPROPERTY(EditDefaultsOnly, Category = "Save")
	int32 MaxAutoSaveSlots = 3;

protected:
	/** Current loaded save game */
	UPROPERTY()
	TObjectPtr<UUWSaveGame> CurrentSave;

	/** Track play time */
	float SessionStartTime = 0.0f;

	/** Get slot name with prefix */
	FString GetFullSlotName(const FString& SlotName) const;

	/** Update play time in current save */
	void UpdatePlayTime();

	/** Handle async save complete - called by lambda */
	void HandleAsyncSaveComplete(const FString& SlotName, bool bSuccess);

	/** Handle async load complete - called by lambda */
	void HandleAsyncLoadComplete(const FString& SlotName, USaveGame* LoadedGame);
};
