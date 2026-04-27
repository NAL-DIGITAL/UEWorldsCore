// Copyright NALWorlds Team. All Rights Reserved.

#include "OfflineProgression/UWOfflineProgressionSubsystem.h"
#include "OfflineProgression/UWOfflineTickable.h"
#include "UWGameplay.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"

// ============================================================================
// Static
// ============================================================================

const FString UUWOfflineProgressionSubsystem::OfflineSaveSlotName = TEXT("UWOfflineProgress");

// ============================================================================
// Lifecycle
// ============================================================================

void UUWOfflineProgressionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Attempt to load previously persisted logout times from the standalone slot.
	LoadOfflineTimes();

	UE_LOG(LogUWGameplay, Log,
		TEXT("UWOfflineProgressionSubsystem initialized. %d logout times loaded."),
		LastLogoutTimes.Num());
}

void UUWOfflineProgressionSubsystem::Deinitialize()
{
	// Persist logout times so they survive unexpected shutdowns.
	SaveOfflineTimes();

	RegisteredTickables.Empty();
	LastLogoutTimes.Empty();

	UE_LOG(LogUWGameplay, Log, TEXT("UWOfflineProgressionSubsystem deinitialized."));
	Super::Deinitialize();
}

// ============================================================================
// Registration
// ============================================================================

void UUWOfflineProgressionSubsystem::RegisterTickable(UObject* Tickable)
{
	if (!Tickable)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWOfflineProgressionSubsystem::RegisterTickable -- null object ignored."));
		return;
	}

	if (!Tickable->GetClass()->ImplementsInterface(UUWOfflineTickable::StaticClass()))
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWOfflineProgressionSubsystem::RegisterTickable -- '%s' does not implement IUWOfflineTickable, ignored."),
			*Tickable->GetName());
		return;
	}

	// Check for duplicates (compare raw pointers via weak ptr resolution)
	for (const TWeakObjectPtr<UObject>& Existing : RegisteredTickables)
	{
		if (Existing.Get() == Tickable)
		{
			return; // Already registered
		}
	}

	RegisteredTickables.Add(Tickable);

	UE_LOG(LogUWGameplay, Verbose,
		TEXT("UWOfflineProgressionSubsystem::RegisterTickable -- registered '%s' (total: %d)."),
		*Tickable->GetName(), RegisteredTickables.Num());
}

void UUWOfflineProgressionSubsystem::UnregisterTickable(UObject* Tickable)
{
	if (!Tickable)
	{
		return;
	}

	RegisteredTickables.RemoveAll([Tickable](const TWeakObjectPtr<UObject>& Weak)
	{
		return !Weak.IsValid() || Weak.Get() == Tickable;
	});
}

int32 UUWOfflineProgressionSubsystem::GetRegisteredTickableCount() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<UObject>& Weak : RegisteredTickables)
	{
		if (Weak.IsValid())
		{
			++Count;
		}
	}
	return Count;
}

// ============================================================================
// Logout / Login Flow
// ============================================================================

void UUWOfflineProgressionSubsystem::RecordLogout(const FString& PlayerID)
{
	if (PlayerID.IsEmpty())
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWOfflineProgressionSubsystem::RecordLogout -- empty PlayerID."));
		return;
	}

	const FDateTime Now = FDateTime::UtcNow();
	LastLogoutTimes.Add(PlayerID, Now);

	UE_LOG(LogUWGameplay, Log,
		TEXT("UWOfflineProgressionSubsystem::RecordLogout -- recorded logout for '%s' at %s."),
		*PlayerID, *Now.ToString());

	// Persist immediately so that a crash after logout doesn't lose the timestamp.
	SaveOfflineTimes();

	OnLogoutRecorded.Broadcast(PlayerID);
}

float UUWOfflineProgressionSubsystem::ProcessLogin(const FString& PlayerID)
{
	if (!bEnabled)
	{
		UE_LOG(LogUWGameplay, Verbose,
			TEXT("UWOfflineProgressionSubsystem::ProcessLogin -- disabled, skipping."));
		return 0.0f;
	}

	if (PlayerID.IsEmpty())
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWOfflineProgressionSubsystem::ProcessLogin -- empty PlayerID."));
		return 0.0f;
	}

	const FDateTime* LogoutTime = LastLogoutTimes.Find(PlayerID);
	if (!LogoutTime)
	{
		UE_LOG(LogUWGameplay, Log,
			TEXT("UWOfflineProgressionSubsystem::ProcessLogin -- no logout time for '%s' (first login?), skipping."),
			*PlayerID);
		return 0.0f;
	}

	const FDateTime Now = FDateTime::UtcNow();
	const FTimespan Elapsed = Now - *LogoutTime;

	// Guard against negative elapsed (clock rollback, time zone change, etc.)
	if (Elapsed.GetTotalSeconds() <= 0.0)
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWOfflineProgressionSubsystem::ProcessLogin -- non-positive elapsed time for '%s' (%.1f s), skipping."),
			*PlayerID, Elapsed.GetTotalSeconds());
		// Update the logout time to now so next session is clean.
		LastLogoutTimes.Add(PlayerID, Now);
		return 0.0f;
	}

	// Apply multiplier and global cap.
	float RawSeconds = static_cast<float>(Elapsed.GetTotalSeconds());
	float ScaledSeconds = RawSeconds * FMath::Max(0.0f, GlobalTimeMultiplier);
	float ClampedSeconds = FMath::Min(ScaledSeconds, FMath::Max(0.0f, GlobalMaxOfflineSeconds));

	UE_LOG(LogUWGameplay, Log,
		TEXT("UWOfflineProgressionSubsystem::ProcessLogin -- player '%s': raw=%.0fs, scaled=%.0fs, clamped=%.0fs."),
		*PlayerID, RawSeconds, ScaledSeconds, ClampedSeconds);

	// Prune stale tickables before iterating.
	PruneStaleTickables();

	int32 TickableCount = 0;
	bool bAnyTickableExecuted = false;
	for (const TWeakObjectPtr<UObject>& Weak : RegisteredTickables)
	{
		UObject* Obj = Weak.Get();
		if (!Obj)
		{
			continue;
		}

		// Get per-object cap. If MaxOffline <= 0, treat as "no per-object cap" and use the
		// global ClampedSeconds. This avoids silently fast-forwarding zero seconds when an
		// implementer leaves GetMaxOfflineSeconds at the default 0.
		float MaxOffline = IUWOfflineTickable::Execute_GetMaxOfflineSeconds(Obj);
		float PerObjectSeconds;
		if (MaxOffline <= 0.0f)
		{
			PerObjectSeconds = ClampedSeconds;
		}
		else
		{
			PerObjectSeconds = FMath::Min(ClampedSeconds, MaxOffline);
		}

		if (PerObjectSeconds > 0.0f)
		{
			IUWOfflineTickable::Execute_FastForward(Obj, PerObjectSeconds);
			++TickableCount;
			bAnyTickableExecuted = true;

			UE_LOG(LogUWGameplay, Verbose,
				TEXT("  FastForward '%s': %.0fs (cap: %.0fs)."),
				*Obj->GetName(), PerObjectSeconds, MaxOffline);
		}
	}

	UE_LOG(LogUWGameplay, Log,
		TEXT("UWOfflineProgressionSubsystem::ProcessLogin -- fast-forwarded %d tickables for '%s'."),
		TickableCount, *PlayerID);

	// Only update the logout timestamp if at least one tickable actually advanced.
	// Otherwise we'd silently swallow the elapsed time on the next login.
	if (bAnyTickableExecuted)
	{
		LastLogoutTimes.Add(PlayerID, Now);
		SaveOfflineTimes();
	}

	// Broadcast completion.
	OnOfflineProgressionProcessed.Broadcast(PlayerID, ClampedSeconds);

	return ClampedSeconds;
}

bool UUWOfflineProgressionSubsystem::HasLogoutTime(const FString& PlayerID) const
{
	return LastLogoutTimes.Contains(PlayerID);
}

float UUWOfflineProgressionSubsystem::GetElapsedSinceLogout(const FString& PlayerID) const
{
	const FDateTime* LogoutTime = LastLogoutTimes.Find(PlayerID);
	if (!LogoutTime)
	{
		return 0.0f;
	}

	const FTimespan Elapsed = FDateTime::UtcNow() - *LogoutTime;
	return FMath::Max(0.0f, static_cast<float>(Elapsed.GetTotalSeconds()));
}

void UUWOfflineProgressionSubsystem::ClearLogoutTime(const FString& PlayerID)
{
	LastLogoutTimes.Remove(PlayerID);
}

void UUWOfflineProgressionSubsystem::ClearAllLogoutTimes()
{
	LastLogoutTimes.Empty();
}

// ============================================================================
// Persistence -- Standalone Save Slot (crash recovery)
// ============================================================================

void UUWOfflineProgressionSubsystem::SaveOfflineTimes()
{
	// Serialize logout times into a lightweight binary buffer.
	TArray<uint8> Buffer;
	FMemoryWriter Writer(Buffer);
	SerializeLogoutTimes(Writer);

	const FString SaveDir = FPaths::ProjectSavedDir() / TEXT("OfflineProgression");
	const FString FilePath = SaveDir / TEXT("LogoutTimes.bin");

	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.CreateDirectoryTree(*SaveDir);

	if (FFileHelper::SaveArrayToFile(Buffer, *FilePath))
	{
		UE_LOG(LogUWGameplay, Verbose,
			TEXT("UWOfflineProgressionSubsystem::SaveOfflineTimes -- saved %d bytes to '%s'."),
			Buffer.Num(), *FilePath);
	}
	else
	{
		UE_LOG(LogUWGameplay, Warning,
			TEXT("UWOfflineProgressionSubsystem::SaveOfflineTimes -- failed to write '%s'."),
			*FilePath);
	}
}

void UUWOfflineProgressionSubsystem::LoadOfflineTimes()
{
	const FString FilePath = FPaths::ProjectSavedDir() / TEXT("OfflineProgression") / TEXT("LogoutTimes.bin");

	TArray<uint8> Buffer;
	if (!FFileHelper::LoadFileToArray(Buffer, *FilePath))
	{
		UE_LOG(LogUWGameplay, Verbose,
			TEXT("UWOfflineProgressionSubsystem::LoadOfflineTimes -- no saved data at '%s'."),
			*FilePath);
		return;
	}

	if (Buffer.Num() == 0)
	{
		return;
	}

	FMemoryReader Reader(Buffer);
	SerializeLogoutTimes(Reader);

	UE_LOG(LogUWGameplay, Log,
		TEXT("UWOfflineProgressionSubsystem::LoadOfflineTimes -- loaded %d entries from '%s'."),
		LastLogoutTimes.Num(), *FilePath);
}

// ============================================================================
// IUWModuleSaveable
// ============================================================================

FName UUWOfflineProgressionSubsystem::GetSaveKey() const
{
	return FName(TEXT("OfflineProgression"));
}

void UUWOfflineProgressionSubsystem::WriteSaveData(FMemoryWriter& Ar)
{
	SerializeLogoutTimes(Ar);
}

void UUWOfflineProgressionSubsystem::ReadSaveData(FMemoryReader& Ar)
{
	SerializeLogoutTimes(Ar);
}

// ============================================================================
// Internal Helpers
// ============================================================================

void UUWOfflineProgressionSubsystem::PruneStaleTickables()
{
	RegisteredTickables.RemoveAll([](const TWeakObjectPtr<UObject>& Weak)
	{
		return !Weak.IsValid();
	});
}

void UUWOfflineProgressionSubsystem::SerializeLogoutTimes(FArchive& Ar)
{
	// Version tag for future-proofing.
	int32 Version = 1;
	Ar << Version;

	if (Ar.IsLoading())
	{
		LastLogoutTimes.Empty();

		int32 Count = 0;
		Ar << Count;

		// Sanity check: reject unreasonable counts (corrupted data).
		if (Count < 0 || Count > 100000)
		{
			UE_LOG(LogUWGameplay, Warning,
				TEXT("UWOfflineProgressionSubsystem::SerializeLogoutTimes -- "
				     "invalid entry count %d, aborting load."), Count);
			return;
		}

		for (int32 i = 0; i < Count; ++i)
		{
			FString PlayerID;
			Ar << PlayerID;

			int64 Ticks = 0;
			Ar << Ticks;

			if (!PlayerID.IsEmpty())
			{
				LastLogoutTimes.Add(PlayerID, FDateTime(Ticks));
			}
		}
	}
	else
	{
		int32 Count = LastLogoutTimes.Num();
		Ar << Count;

		for (auto& Pair : LastLogoutTimes)
		{
			FString PlayerID = Pair.Key;
			int64 Ticks = Pair.Value.GetTicks();

			Ar << PlayerID;
			Ar << Ticks;
		}
	}
}
