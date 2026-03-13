// Copyright NALWorlds Team. All Rights Reserved.

#include "Save/UWSaveSubsystem.h"
#include "Save/UWSaveGame.h"
#include "Core/UWSubsystem.h"
#include "Primitives/UWPrimitive.h"
#include "Kismet/GameplayStatics.h"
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
	Delegate.BindLambda([this, SlotName](const FString& InSlotName, const int32 InUserIndex, bool bSuccess)
	{
		HandleAsyncSaveComplete(SlotName, bSuccess);
	});
	UGameplayStatics::AsyncSaveGameToSlot(CurrentSave, FullSlotName, UserIndex, Delegate);
}

void UUWSaveSubsystem::HandleAsyncSaveComplete(const FString& SlotName, bool bSuccess)
{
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

	CurrentSave = Cast<UUWSaveGame>(LoadedGame);
	if (!CurrentSave)
	{
		OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::InvalidData);
		return false;
	}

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
	Delegate.BindLambda([this, SlotName](const FString& InSlotName, const int32 InUserIndex, USaveGame* LoadedGame)
	{
		HandleAsyncLoadComplete(SlotName, LoadedGame);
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

	CurrentSave = Cast<UUWSaveGame>(LoadedGame);
	if (!CurrentSave)
	{
		OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::InvalidData);
		return;
	}

	SessionStartTime = FPlatformTime::Seconds();
	OnLoadCompleted.Broadcast(SlotName, EUWSaveResult::Success);
}

bool UUWSaveSubsystem::DeleteSave(const FString& SlotName, int32 UserIndex)
{
	FString FullSlotName = GetFullSlotName(SlotName);
	return UGameplayStatics::DeleteGameInSlot(FullSlotName, UserIndex);
}

bool UUWSaveSubsystem::DoesSaveExist(const FString& SlotName, int32 UserIndex) const
{
	FString FullSlotName = GetFullSlotName(SlotName);
	return UGameplayStatics::DoesSaveGameExist(FullSlotName, UserIndex);
}

TArray<FUWSaveHeader> UUWSaveSubsystem::GetAllSaveHeaders(int32 UserIndex)
{
	TArray<FUWSaveHeader> Headers;

	// Scan for save files by trying common slot names
	// In a real implementation, you might want to use ISaveGameSystem or platform-specific enumeration
	for (int32 i = 0; i < 100; ++i)
	{
		FString SlotName = FString::Printf(TEXT("%d"), i);
		FString FullSlotName = GetFullSlotName(SlotName);

		if (UGameplayStatics::DoesSaveGameExist(FullSlotName, UserIndex))
		{
			if (USaveGame* LoadedGame = UGameplayStatics::LoadGameFromSlot(FullSlotName, UserIndex))
			{
				if (UUWSaveGame* UWSave = Cast<UUWSaveGame>(LoadedGame))
				{
					Headers.Add(UWSave->Header);
				}
			}
		}
	}

	// Also check autosaves and quicksaves
	TArray<FString> SpecialSlots = { TEXT("Quicksave"), TEXT("Autosave_0"), TEXT("Autosave_1"), TEXT("Autosave_2") };
	for (const FString& SpecialSlot : SpecialSlots)
	{
		FString FullSlotName = GetFullSlotName(SpecialSlot);
		if (UGameplayStatics::DoesSaveGameExist(FullSlotName, UserIndex))
		{
			if (USaveGame* LoadedGame = UGameplayStatics::LoadGameFromSlot(FullSlotName, UserIndex))
			{
				if (UUWSaveGame* UWSave = Cast<UUWSaveGame>(LoadedGame))
				{
					Headers.Add(UWSave->Header);
				}
			}
		}
	}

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
