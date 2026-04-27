// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Save/UWSaveTypes.h"
#include "UWSaveGame.generated.h"

/** Wrapper for byte buffer to use as TMap value (UHT limitation). */
USTRUCT()
struct FUWModuleSaveBuffer
{
	GENERATED_BODY()

	UPROPERTY(SaveGame)
	TArray<uint8> Data;
};

/**
 * Main save game class for UE Worlds.
 * Contains all saved game state.
 */
UCLASS()
class UEWORLDSCORE_API UUWSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UUWSaveGame();

	/** Save header with metadata */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	FUWSaveHeader Header;

	/** Player character data */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	FUWSavedCharacter PlayerCharacter;

	/** Additional characters (party members, companions) */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	TArray<FUWSavedCharacter> AdditionalCharacters;

	/** World data per level */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	TArray<FUWSavedWorld> Worlds;

	/** Economy data (currencies, owned items, daily rewards) */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	FUWSavedEconomy Economy;

	/** Global game flags */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	TMap<FName, bool> GameFlags;

	/** Global game variables */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	TMap<FName, float> GameVariables;

	/** Global string variables */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	TMap<FName, FString> GameStrings;

	/** Custom game data (JSON) */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Save")
	FString CustomDataJSON;

	/**
	 * Generic module save data.
	 * Each key is a module's GetSaveKey() (e.g., "Inventory", "Quest", "Economy").
	 * Each value is the serialized byte buffer from IUWModuleSaveable::WriteSaveData().
	 * This allows modules to contribute save data without the core knowing their types.
	 */
	UPROPERTY(SaveGame)
	TMap<FName, FUWModuleSaveBuffer> ModuleSaveData;

	// Helper functions

	/** Get world data for a specific level (returns false if not found) */
	UFUNCTION(BlueprintCallable, Category = "Save")
	bool GetWorldData(FName WorldName, FUWSavedWorld& OutWorldData) const;

	/** Get or create world data for a specific level (returns index) */
	UFUNCTION(BlueprintCallable, Category = "Save")
	int32 GetOrCreateWorldDataIndex(FName WorldName);

	/** C++ helper to get world data pointer */
	FUWSavedWorld* GetWorldDataPtr(FName WorldName);

	/** C++ helper to get or create world data reference */
	FUWSavedWorld& GetOrCreateWorldData(FName WorldName);

	/** Check if a game flag is set */
	UFUNCTION(BlueprintPure, Category = "Save")
	bool GetGameFlag(FName FlagName, bool DefaultValue = false) const;

	/** Set a game flag */
	UFUNCTION(BlueprintCallable, Category = "Save")
	void SetGameFlag(FName FlagName, bool Value);

	/** Get a game variable */
	UFUNCTION(BlueprintPure, Category = "Save")
	float GetGameVariable(FName VariableName, float DefaultValue = 0.0f) const;

	/** Set a game variable */
	UFUNCTION(BlueprintCallable, Category = "Save")
	void SetGameVariable(FName VariableName, float Value);

	/** Get a game string */
	UFUNCTION(BlueprintPure, Category = "Save")
	FString GetGameString(FName StringName, const FString& DefaultValue = TEXT("")) const;

	/** Set a game string */
	UFUNCTION(BlueprintCallable, Category = "Save")
	void SetGameString(FName StringName, const FString& Value);

	/** Get save version */
	static int32 GetCurrentSaveVersion() { return CurrentSaveVersion; }

	/**
	 * Migrate save data from an older version to the current version.
	 * Applies version-specific fixups sequentially (FromVersion → FromVersion+1 → ... → ToVersion).
	 *
	 * @param FromVersion  The version the save was created with
	 * @param ToVersion    The target version to migrate to
	 * @return true if migration succeeded, false on error
	 */
	bool MigrateSaveData(int32 FromVersion, int32 ToVersion);

protected:
	static constexpr int32 CurrentSaveVersion = 2;
};
