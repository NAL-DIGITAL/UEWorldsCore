// Copyright NALWorlds Team. All Rights Reserved.

#include "Save/UWSaveSubsystem.h"
#include "Save/UWSaveGame.h"
#include "Save/IUWModuleSaveable.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "Kismet/GameplayStatics.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "UEWorldsCore.h"

void UUWSaveSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SessionStartTime = FPlatformTime::Seconds();
}

void UUWSaveSubsystem::Deinitialize()
{
	CurrentSave = nullptr;
	Super::Deinitialize();
}

FString UUWSaveSubsystem::GetFullSlotName(const FString& SlotName) const
{
	return SaveSlotPrefix + SlotName;
}

void UUWSaveSubsystem::UpdatePlayTime()
{
	if (CurrentSave)
	{
		float SessionTime = FPlatformTime::Seconds() - SessionStartTime;
		CurrentSave->Header.PlayTime += SessionTime;
		SessionStartTime = FPlatformTime::Seconds();
	}
}

bool UUWSaveSubsystem::SaveGame(const FString& SlotName, int32 UserIndex)
{
	if (!CurrentSave)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("UWSaveSubsystem::SaveGame - No active save to save"));
		return false;
	}

	UpdatePlayTime();
	CurrentSave->Header.SlotName = SlotName;
	CurrentSave->Header.SaveTime = FDateTime::Now();
	CurrentSave->Header.SaveVersion = UUWSaveGame::GetCurrentSaveVersion();

	if (UWorld* World = GetWorld())
	{
		CurrentSave->Header.CurrentLevel = *World->GetMapName();
	}

	FString FullSlotName = GetFullSlotName(SlotName);
	bool bSuccess = UGameplayStatics::SaveGameToSlot(CurrentSave, FullSlotName, UserIndex);

	InvalidateHeaderCache();
	OnSaveCompleted.Broadcast(SlotName, bSuccess ? EUWSaveResult::Success : EUWSaveResult::IOError);
	return bSuccess;
}

void UUWSaveSubsystem::SaveGameAsync(const FString& SlotName, int32 UserIndex)
{
	if (!CurrentSave)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("UWSaveSubsystem::SaveGameAsync - No active save"));
		OnSaveCompleted.Broadcast(SlotName, EUWSaveResult::InvalidData);
		return;
	}

	UpdatePlayTime();
	CurrentSave->Header.SlotName = SlotName;
	CurrentSave->Header.SaveTime = FDateTime::Now();
	CurrentSave->Header.SaveVersion = UUWSaveGame::GetCurrentSaveVersion();

	if (UWorld* World = GetWorld())
	{
		CurrentSave->Header.CurrentLevel = *World->GetMapName();
	}

	FString FullSlotName = GetFullSlotName(SlotName);

	FAsyncSaveGameToSlotDelegate Delegate;
	TWeakObjectPtr<UUWSaveSubsystem> WeakThis(this);
	Delegate.BindLambda([WeakThis, SlotName](const FString& InSlotName, const int32 InUserIndex, bool bSuccess)
	{
		if (UUWSaveSubsystem* Self = WeakThis.Get())
		{
			Self->HandleAsyncSaveComplete(SlotName, bSuccess);
		}
	});
	UGameplayStatics::AsyncSaveGameToSlot(CurrentSave, FullSlotName, UserIndex, Delegate);
}

void UUWSaveSubsystem::HandleAsyncSaveComplete(const FString& SlotName, bool bSuccess)
{
	InvalidateHeaderCache();
	OnSaveCompleted.Broadcast(SlotName, bSuccess ? EUWSaveResult::Success : EUWSaveResult::IOError);
}

bool UUWSaveSubsystem::LoadGame(const FString& SlotName, int32 UserIndex)
{
	FString FullSlotName = GetFullSlotName(SlotName);

	if (!UGameplayStatics::DoesSaveGameExist(FullSlotName, UserIndex))
	{
		OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::SlotNotFound);
		return false;
	}

	USaveGame* LoadedGame = UGameplayStatics::LoadGameFromSlot(FullSlotName, UserIndex);
	if (!LoadedGame)
	{
		OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::IOError);
		return false;
	}

	UUWSaveGame* LoadedSave = Cast<UUWSaveGame>(LoadedGame);
	if (!LoadedSave)
	{
		OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::InvalidData);
		return false;
	}

	// Validate version and migrate if needed
	EUWSaveResult ValidationResult;
	if (!ValidateAndMigrateSave(LoadedSave, ValidationResult))
	{
		OnLoadCompleted.Broadcast(SlotName, ValidationResult);
		return false;
	}

	CurrentSave = LoadedSave;
	SessionStartTime = FPlatformTime::Seconds();
	OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::Success);
	return true;
}

void UUWSaveSubsystem::LoadGameAsync(const FString& SlotName, int32 UserIndex)
{
	FString FullSlotName = GetFullSlotName(SlotName);

	if (!UGameplayStatics::DoesSaveGameExist(FullSlotName, UserIndex))
	{
		OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::SlotNotFound);
		return;
	}

	FAsyncLoadGameFromSlotDelegate Delegate;
	TWeakObjectPtr<UUWSaveSubsystem> WeakThis(this);
	Delegate.BindLambda([WeakThis, SlotName](const FString& InSlotName, const int32 InUserIndex, USaveGame* LoadedGame)
	{
		if (UUWSaveSubsystem* Self = WeakThis.Get())
		{
			Self->HandleAsyncLoadComplete(SlotName, LoadedGame);
		}
	});
	UGameplayStatics::AsyncLoadGameFromSlot(FullSlotName, UserIndex, Delegate);
}

void UUWSaveSubsystem::HandleAsyncLoadComplete(const FString& SlotName, USaveGame* LoadedGame)
{
	if (!LoadedGame)
	{
		OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::IOError);
		return;
	}

	UUWSaveGame* LoadedSave = Cast<UUWSaveGame>(LoadedGame);
	if (!LoadedSave)
	{
		OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::InvalidData);
		return;
	}

	// Validate version and migrate if needed
	EUWSaveResult ValidationResult;
	if (!ValidateAndMigrateSave(LoadedSave, ValidationResult))
	{
		OnLoadCompleted.Broadcast(SlotName, ValidationResult);
		return;
	}

	CurrentSave = LoadedSave;
	SessionStartTime = FPlatformTime::Seconds();
	OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::Success);
}

bool UUWSaveSubsystem::DeleteSave(const FString& SlotName, int32 UserIndex)
{
	FString FullSlotName = GetFullSlotName(SlotName);
	bool bDeleted = UGameplayStatics::DeleteGameInSlot(FullSlotName, UserIndex);
	if (bDeleted)
	{
		InvalidateHeaderCache();
	}
	return bDeleted;
}

bool UUWSaveSubsystem::DoesSaveExist(const FString& SlotName, int32 UserIndex) const
{
	FString FullSlotName = GetFullSlotName(SlotName);
	return UGameplayStatics::DoesSaveGameExist(FullSlotName, UserIndex);
}

TArray<FUWSaveHeader> UUWSaveSubsystem::GetAllSaveHeaders(int32 UserIndex)
{
	// Return cached headers if available (invalidated on save/delete)
	if (CachedHeaders.IsSet())
	{
		return CachedHeaders.GetValue();
	}

	TArray<FUWSaveHeader> Headers;

	// Helper lambda: load a save, extract header, and immediately release the full object.
	// This prevents holding multiple fully-deserialized saves in memory simultaneously.
	auto ExtractHeader = [&Headers, UserIndex](const FString& FullSlotName)
	{
		if (!UGameplayStatics::DoesSaveGameExist(FullSlotName, UserIndex))
		{
			return false;
		}

		USaveGame* LoadedGame = UGameplayStatics::LoadGameFromSlot(FullSlotName, UserIndex);
		if (!LoadedGame)
		{
			return false;
		}

		if (UUWSaveGame* UWSave = Cast<UUWSaveGame>(LoadedGame))
		{
			// Copy the header (lightweight struct) then let the save object be GC'd
			Headers.Add(UWSave->Header);
		}

		// Clear the local reference so the full save object can be garbage collected.
		// The UObject is outer'd to the transient package, so once no references
		// remain it becomes eligible for collection.
		LoadedGame = nullptr;
		return true;
	};

	// Scan numbered save slots — stop after 3 consecutive misses (saves are
	// typically sequential, so a gap of 3 means no more saves).
	int32 ConsecutiveMisses = 0;
	for (int32 i = 0; i < 100 && ConsecutiveMisses < 3; ++i)
	{
		FString SlotName = FString::Printf(TEXT("%d"), i);
		FString FullSlotName = GetFullSlotName(SlotName);

		if (ExtractHeader(FullSlotName))
		{
			ConsecutiveMisses = 0;
		}
		else
		{
			if (UGameplayStatics::DoesSaveGameExist(FullSlotName, UserIndex))
			{
				// Exists but failed to load/cast — still counts as found
				ConsecutiveMisses = 0;
			}
			else
			{
				++ConsecutiveMisses;
			}
		}
	}

	// Also check autosaves and quicksaves
	static const TArray<FString> SpecialSlots = { TEXT("Quicksave"), TEXT("Autosave_0"), TEXT("Autosave_1"), TEXT("Autosave_2") };
	for (const FString& SpecialSlot : SpecialSlots)
	{
		FString FullSlotName = GetFullSlotName(SpecialSlot);
		ExtractHeader(FullSlotName);
	}

	// Cache the results for subsequent calls within this session
	CachedHeaders = Headers;

	return Headers;
}

UUWSaveGame* UUWSaveSubsystem::CreateNewSave()
{
	CurrentSave = NewObject<UUWSaveGame>(this);
	SessionStartTime = FPlatformTime::Seconds();
	return CurrentSave;
}

void UUWSaveSubsystem::SaveWorldState()
{
	if (!CurrentSave)
	{
		return;
	}

	UUWSubsystem* UWSubsystem = GetGameInstance()->GetSubsystem<UUWSubsystem>();
	if (!UWSubsystem)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FName WorldName = *World->GetMapName();
	FUWSavedWorld& SavedWorld = CurrentSave->GetOrCreateWorldData(WorldName);
	SavedWorld.Primitives.Empty();

	// Save all primitives
	for (AUWPrimitive* Primitive : UWSubsystem->GetAllPrimitives())
	{
		if (!Primitive || Primitive->PrimitiveID.IsNone())
		{
			continue;
		}

		FUWSavedPrimitive SavedPrimitive;
		SavedPrimitive.PrimitiveID = Primitive->PrimitiveID;
		SavedPrimitive.State = static_cast<uint8>(Primitive->CurrentState);
		SavedWorld.Primitives.Add(SavedPrimitive);
	}
}

void UUWSaveSubsystem::LoadWorldState()
{
	if (!CurrentSave)
	{
		return;
	}

	UUWSubsystem* UWSubsystem = GetGameInstance()->GetSubsystem<UUWSubsystem>();
	if (!UWSubsystem)
	{
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	FName WorldName = *World->GetMapName();
	FUWSavedWorld* SavedWorld = CurrentSave->GetWorldDataPtr(WorldName);
	if (!SavedWorld)
	{
		return;
	}

	// Restore primitive states
	for (const FUWSavedPrimitive& SavedPrimitive : SavedWorld->Primitives)
	{
		if (AUWPrimitive* Primitive = UWSubsystem->FindPrimitiveByID(SavedPrimitive.PrimitiveID))
		{
			EUWPrimitiveState TargetState = static_cast<EUWPrimitiveState>(SavedPrimitive.State);

			switch (TargetState)
			{
			case EUWPrimitiveState::Active:
				Primitive->Activate();
				break;
			case EUWPrimitiveState::Inactive:
				Primitive->Deactivate();
				break;
			case EUWPrimitiveState::Disabled:
				Primitive->Disable();
				break;
			}
		}
	}
}

void UUWSaveSubsystem::CollectModuleSaveData()
{
	if (!CurrentSave)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("UWSaveSubsystem::CollectModuleSaveData - No active save"));
		return;
	}

	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return;
	}

	// Iterate all GameInstance subsystems looking for IUWModuleSaveable implementors
	const TArray<UGameInstanceSubsystem*> Subsystems = GI->GetSubsystemArrayCopy<UGameInstanceSubsystem>();
	for (UGameInstanceSubsystem* Subsystem : Subsystems)
	{
		if (!Subsystem)
		{
			continue;
		}

		IUWModuleSaveable* Saveable = Cast<IUWModuleSaveable>(Subsystem);
		if (!Saveable)
		{
			continue;
		}

		FName SaveKey = Saveable->GetSaveKey();
		if (SaveKey.IsNone())
		{
			UE_LOG(LogUEWorldsCore, Warning, TEXT("UWSaveSubsystem::CollectModuleSaveData - Subsystem %s returned empty SaveKey, skipping"),
				*Subsystem->GetClass()->GetName());
			continue;
		}

		TArray<uint8> Buffer;
		FMemoryWriter Writer(Buffer);
		Saveable->WriteSaveData(Writer);

		FUWModuleSaveBuffer SaveBuffer;
		SaveBuffer.Data = MoveTemp(Buffer);
		CurrentSave->ModuleSaveData.Add(SaveKey, MoveTemp(SaveBuffer));

		UE_LOG(LogUEWorldsCore, Log, TEXT("UWSaveSubsystem::CollectModuleSaveData - Collected %d bytes from module '%s'"),
			CurrentSave->ModuleSaveData[SaveKey].Data.Num(), *SaveKey.ToString());
	}
}

void UUWSaveSubsystem::RestoreModuleSaveData()
{
	if (!CurrentSave)
	{
		UE_LOG(LogUEWorldsCore, Warning, TEXT("UWSaveSubsystem::RestoreModuleSaveData - No active save"));
		return;
	}

	UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return;
	}

	// Iterate all GameInstance subsystems looking for IUWModuleSaveable implementors
	const TArray<UGameInstanceSubsystem*> Subsystems = GI->GetSubsystemArrayCopy<UGameInstanceSubsystem>();
	for (UGameInstanceSubsystem* Subsystem : Subsystems)
	{
		if (!Subsystem)
		{
			continue;
		}

		IUWModuleSaveable* Saveable = Cast<IUWModuleSaveable>(Subsystem);
		if (!Saveable)
		{
			continue;
		}

		FName SaveKey = Saveable->GetSaveKey();
		if (SaveKey.IsNone())
		{
			continue;
		}

		FUWModuleSaveBuffer* BufferPtr = CurrentSave->ModuleSaveData.Find(SaveKey);
		if (!BufferPtr || BufferPtr->Data.Num() == 0)
		{
			UE_LOG(LogUEWorldsCore, Verbose, TEXT("UWSaveSubsystem::RestoreModuleSaveData - No saved data for module '%s'"),
				*SaveKey.ToString());
			continue;
		}

		FMemoryReader Reader(BufferPtr->Data);
		Saveable->ReadSaveData(Reader);

		UE_LOG(LogUEWorldsCore, Log, TEXT("UWSaveSubsystem::RestoreModuleSaveData - Restored %d bytes to module '%s'"),
			BufferPtr->Data.Num(), *SaveKey.ToString());
	}
}

// ---------------------------------------------------------------------------
// Save version validation and migration
// ---------------------------------------------------------------------------

bool UUWSaveSubsystem::ValidateAndMigrateSave(UUWSaveGame* LoadedSave, EUWSaveResult& OutResult)
{
	if (!LoadedSave)
	{
		OutResult = EUWSaveResult::InvalidData;
		return false;
	}

	const int32 SavedVersion = LoadedSave->Header.SaveVersion;
	const int32 CurrentVersion = UUWSaveGame::GetCurrentSaveVersion();

	// Save from a newer version of the game — refuse to load
	if (SavedVersion > CurrentVersion)
	{
		UE_LOG(LogUEWorldsCore, Error,
			TEXT("UWSaveSubsystem::ValidateAndMigrateSave - Save file is from a newer version (%d) than current (%d). "
				 "Cannot load saves from future versions. Please update the game."),
			SavedVersion, CurrentVersion);
		OutResult = EUWSaveResult::VersionTooNew;
		return false;
	}

	// Save needs migration
	if (SavedVersion < CurrentVersion)
	{
		UE_LOG(LogUEWorldsCore, Log,
			TEXT("UWSaveSubsystem::ValidateAndMigrateSave - Save version %d is older than current %d, migrating..."),
			SavedVersion, CurrentVersion);

		if (!LoadedSave->MigrateSaveData(SavedVersion, CurrentVersion))
		{
			UE_LOG(LogUEWorldsCore, Error,
				TEXT("UWSaveSubsystem::ValidateAndMigrateSave - Migration from version %d to %d failed"),
				SavedVersion, CurrentVersion);
			OutResult = EUWSaveResult::InvalidData;
			return false;
		}

		UE_LOG(LogUEWorldsCore, Log,
			TEXT("UWSaveSubsystem::ValidateAndMigrateSave - Successfully migrated save from version %d to %d"),
			SavedVersion, CurrentVersion);
	}

	OutResult = EUWSaveResult::Success;
	return true;
}

// ---------------------------------------------------------------------------
// Header cache management
// ---------------------------------------------------------------------------

void UUWSaveSubsystem::InvalidateHeaderCache()
{
	CachedHeaders.Reset();
}
