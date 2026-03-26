// Copyright NALWorlds Team. All Rights Reserved.

#include "Save/UWSaveGame.h"
#include "UEWorldsCore.h"

UUWSaveGame::UUWSaveGame()
{
	Header.SaveVersion = CurrentSaveVersion;
	Header.SaveTime = FDateTime::Now();
}

bool UUWSaveGame::GetWorldData(FName WorldName, FUWSavedWorld& OutWorldData) const
{
	for (const FUWSavedWorld& World : Worlds)
	{
		if (World.WorldName == WorldName)
		{
			OutWorldData = World;
			return true;
		}
	}
	return false;
}

int32 UUWSaveGame::GetOrCreateWorldDataIndex(FName WorldName)
{
	for (int32 i = 0; i < Worlds.Num(); ++i)
	{
		if (Worlds[i].WorldName == WorldName)
		{
			return i;
		}
	}

	FUWSavedWorld NewWorld;
	NewWorld.WorldName = WorldName;
	return Worlds.Add(NewWorld);
}

FUWSavedWorld* UUWSaveGame::GetWorldDataPtr(FName WorldName)
{
	for (FUWSavedWorld& World : Worlds)
	{
		if (World.WorldName == WorldName)
		{
			return &World;
		}
	}
	return nullptr;
}

FUWSavedWorld& UUWSaveGame::GetOrCreateWorldData(FName WorldName)
{
	if (FUWSavedWorld* Existing = GetWorldDataPtr(WorldName))
	{
		return *Existing;
	}

	FUWSavedWorld NewWorld;
	NewWorld.WorldName = WorldName;
	return Worlds.Add_GetRef(NewWorld);
}

bool UUWSaveGame::GetGameFlag(FName FlagName, bool DefaultValue) const
{
	if (const bool* Value = GameFlags.Find(FlagName))
	{
		return *Value;
	}
	return DefaultValue;
}

void UUWSaveGame::SetGameFlag(FName FlagName, bool Value)
{
	GameFlags.Add(FlagName, Value);
}

float UUWSaveGame::GetGameVariable(FName VariableName, float DefaultValue) const
{
	if (const float* Value = GameVariables.Find(VariableName))
	{
		return *Value;
	}
	return DefaultValue;
}

void UUWSaveGame::SetGameVariable(FName VariableName, float Value)
{
	GameVariables.Add(VariableName, Value);
}

FString UUWSaveGame::GetGameString(FName StringName, const FString& DefaultValue) const
{
	if (const FString* Value = GameStrings.Find(StringName))
	{
		return *Value;
	}
	return DefaultValue;
}

void UUWSaveGame::SetGameString(FName StringName, const FString& Value)
{
	GameStrings.Add(StringName, Value);
}

bool UUWSaveGame::MigrateSaveData(int32 FromVersion, int32 ToVersion)
{
	if (FromVersion == ToVersion)
	{
		return true;
	}

	if (FromVersion > ToVersion)
	{
		UE_LOG(LogUEWorldsCore, Error,
			TEXT("UWSaveGame::MigrateSaveData - Cannot downgrade save from version %d to %d"),
			FromVersion, ToVersion);
		return false;
	}

	UE_LOG(LogUEWorldsCore, Log,
		TEXT("UWSaveGame::MigrateSaveData - Migrating save from version %d to %d"),
		FromVersion, ToVersion);

	// Apply migrations sequentially: v1→v2, v2→v3, etc.
	for (int32 Version = FromVersion; Version < ToVersion; ++Version)
	{
		switch (Version)
		{
		case 1:
			// v1 → v2: Migrate economy parallel arrays to FUWSavedCurrencyEntry
			UE_LOG(LogUEWorldsCore, Log,
				TEXT("UWSaveGame::MigrateSaveData - v1→v2: Migrating economy currency arrays to structured entries"));
			Economy.MigrateLegacyArrays();
			break;

		default:
			// Unknown intermediate version — this shouldn't happen if CurrentSaveVersion is correct
			UE_LOG(LogUEWorldsCore, Warning,
				TEXT("UWSaveGame::MigrateSaveData - No migration logic for version %d → %d"),
				Version, Version + 1);
			break;
		}
	}

	// Stamp the new version into the header
	Header.SaveVersion = ToVersion;

	UE_LOG(LogUEWorldsCore, Log,
		TEXT("UWSaveGame::MigrateSaveData - Migration complete, save is now version %d"),
		ToVersion);
	return true;
}
