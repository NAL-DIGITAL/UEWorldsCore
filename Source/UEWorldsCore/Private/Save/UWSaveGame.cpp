// Copyright NALWorlds Team. All Rights Reserved.

#include "Save/UWSaveGame.h"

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
