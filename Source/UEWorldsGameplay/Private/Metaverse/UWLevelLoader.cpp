// Copyright NALWorlds Team. All Rights Reserved.

#include "Metaverse/UWLevelLoader.h"
#include "Metaverse/UWLevelPackager.h"
#include "IPlatformFilePak.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/CoreDelegates.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/Engine.h"
#include "UEWorldsGameplay.h"

void UUWLevelLoader::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	CacheDirectory = FPaths::ProjectSavedDir() / TEXT("LevelCache");

	// Auto-mount cached levels
	if (bAutoMountCachedLevels)
	{
		ScanAndMountCachedLevels();
	}

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelLoader initialized. %d levels mounted."), MountedLevels.Num());
}

void UUWLevelLoader::Deinitialize()
{
	// Unmount all levels in reverse order
	UnmountAllLevels();

	Super::Deinitialize();
}

void UUWLevelLoader::MountLevel(const FString& PakFilePath, const FUWLevelMountDelegate& OnComplete)
{
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [this, PakFilePath, OnComplete]()
	{
		FString WorldID;
		FString Error;
		bool bSuccess = MountLevelSync(PakFilePath, WorldID, Error);

		AsyncTask(ENamedThreads::GameThread, [this, bSuccess, WorldID, OnComplete]()
		{
			OnComplete.ExecuteIfBound(bSuccess, WorldID);
		});
	});
}

bool UUWLevelLoader::MountLevelSync(const FString& PakFilePath, FString& OutWorldID, FString& OutError)
{
	// Validate PAK file
	if (!ValidatePakStructure(PakFilePath, OutError))
	{
		return false;
	}

	// Read manifest
	FUWPackageManifest Manifest;
	if (!ReadManifestForPak(PakFilePath, Manifest))
	{
		OutError = TEXT("Failed to read package manifest");
		return false;
	}

	// Check version compatibility
	if (!IsCompatibleVersion(PakFilePath, OutError))
	{
		return false;
	}

	FString WorldID = Manifest.WorldInfo.WorldID;
	OutWorldID = WorldID;

	// Check if already mounted
	if (MountedLevels.Contains(WorldID))
	{
		UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelLoader: Level %s already mounted"), *WorldID);
		return true;
	}

	// Generate mount point
	FString MountPoint = GenerateMountPoint(WorldID);

	// Mount the PAK
	if (!MountPakFile(PakFilePath, MountPoint))
	{
		OutError = TEXT("Failed to mount PAK file");
		return false;
	}

	// Register mounted level
	FUWMountedLevel MountedLevel;
	MountedLevel.WorldID = WorldID;
	MountedLevel.PakFilePath = PakFilePath;
	MountedLevel.MountPoint = MountPoint;
	MountedLevel.Manifest = Manifest;
	MountedLevel.State = EUWLevelLoadState::Mounted;
	MountedLevel.bIsMounted = true;

	MountedLevels.Add(WorldID, MountedLevel);
	MountOrder.Add(WorldID);

	// Broadcast event
	AsyncTask(ENamedThreads::GameThread, [this, WorldID]()
	{
		OnLevelMounted.Broadcast(WorldID, true);
	});

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelLoader: Mounted level %s from %s"), *WorldID, *PakFilePath);

	return true;
}

bool UUWLevelLoader::UnmountLevel(const FString& WorldID)
{
	FUWMountedLevel* MountedLevel = MountedLevels.Find(WorldID);
	if (!MountedLevel)
	{
		return false;
	}

	// Unmount PAK
	if (!UnmountPakFile(MountedLevel->PakFilePath))
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWLevelLoader: Failed to unmount PAK for %s"), *WorldID);
	}

	MountedLevels.Remove(WorldID);
	MountOrder.Remove(WorldID);

	OnLevelUnmounted.Broadcast(WorldID, true);

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelLoader: Unmounted level %s"), *WorldID);

	return true;
}

void UUWLevelLoader::UnmountAllLevels()
{
	// Unmount in reverse order
	for (int32 i = MountOrder.Num() - 1; i >= 0; --i)
	{
		UnmountLevel(MountOrder[i]);
	}

	MountedLevels.Empty();
	MountOrder.Empty();
}

bool UUWLevelLoader::IsLevelMounted(const FString& WorldID) const
{
	return MountedLevels.Contains(WorldID);
}

bool UUWLevelLoader::GetMountedLevelInfo(const FString& WorldID, FUWMountedLevel& OutInfo) const
{
	const FUWMountedLevel* MountedLevel = MountedLevels.Find(WorldID);
	if (MountedLevel)
	{
		OutInfo = *MountedLevel;
		return true;
	}
	return false;
}

TArray<FString> UUWLevelLoader::GetMountedLevelIDs() const
{
	TArray<FString> IDs;
	MountedLevels.GetKeys(IDs);
	return IDs;
}

bool UUWLevelLoader::LoadLevel(const FString& WorldID, const FString& Options)
{
	FString Error;
	if (!CanLoadLevel(WorldID, Error))
	{
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWLevelLoader: Cannot load level %s: %s"), *WorldID, *Error);
		return false;
	}

	FUWMountedLevel* MountedLevel = MountedLevels.Find(WorldID);
	if (!MountedLevel)
	{
		return false;
	}

	MountedLevel->State = EUWLevelLoadState::Loading;

	// Get level path from manifest
	FString LevelPath = MountedLevel->Manifest.MainLevelPath;

	// Build options string
	FString TravelOptions = Options;
	if (!TravelOptions.IsEmpty() && !TravelOptions.StartsWith(TEXT("?")))
	{
		TravelOptions = TEXT("?") + TravelOptions;
	}

	// Open the level
	UGameplayStatics::OpenLevel(GetWorld(), FName(*LevelPath), true, TravelOptions);

	MountedLevel->State = EUWLevelLoadState::Loaded;

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelLoader: Loading level %s (%s)"), *WorldID, *LevelPath);

	return true;
}

FString UUWLevelLoader::GetLevelPath(const FString& WorldID) const
{
	const FUWMountedLevel* MountedLevel = MountedLevels.Find(WorldID);
	if (MountedLevel)
	{
		return MountedLevel->Manifest.MainLevelPath;
	}
	return FString();
}

bool UUWLevelLoader::CanLoadLevel(const FString& WorldID, FString& OutError) const
{
	const FUWMountedLevel* MountedLevel = MountedLevels.Find(WorldID);
	if (!MountedLevel)
	{
		OutError = TEXT("Level not mounted");
		return false;
	}

	if (!MountedLevel->bIsMounted)
	{
		OutError = TEXT("PAK file not mounted");
		return false;
	}

	if (MountedLevel->Manifest.MainLevelPath.IsEmpty())
	{
		OutError = TEXT("No main level path in manifest");
		return false;
	}

	return true;
}

bool UUWLevelLoader::VerifyPakFile(const FString& PakFilePath, FString& OutError)
{
	// Check if file exists
	if (!IFileManager::Get().FileExists(*PakFilePath))
	{
		OutError = TEXT("PAK file does not exist");
		return false;
	}

	// Verify structure
	if (!ValidatePakStructure(PakFilePath, OutError))
	{
		return false;
	}

	// Verify integrity using packager
	UUWLevelPackager* Packager = UUWLevelPackager::Get(GetWorld());
	if (Packager && !Packager->VerifyPackageIntegrity(PakFilePath))
	{
		OutError = TEXT("Package integrity check failed");
		return false;
	}

	return true;
}

bool UUWLevelLoader::IsCompatibleVersion(const FString& PakFilePath, FString& OutError)
{
	FUWPackageManifest Manifest;
	if (!ReadManifestForPak(PakFilePath, Manifest))
	{
		OutError = TEXT("Cannot read manifest");
		return false;
	}

	// Check format version
	if (Manifest.FormatVersion > 1)
	{
		OutError = FString::Printf(TEXT("Package format version %d not supported"), Manifest.FormatVersion);
		return false;
	}

	// Check game version if specified
	if (!Manifest.RequiredGameVersion.IsEmpty())
	{
		// TODO: Compare with current game version
	}

	return true;
}

void UUWLevelLoader::ScanAndMountCachedLevels()
{
	if (!IFileManager::Get().DirectoryExists(*CacheDirectory))
	{
		return;
	}

	// Find all PAK files in cache
	TArray<FString> PakFiles;
	IFileManager::Get().FindFilesRecursive(PakFiles, *CacheDirectory, TEXT("*.pak"), true, false);

	for (const FString& PakFile : PakFiles)
	{
		FString WorldID;
		FString Error;
		if (MountLevelSync(PakFile, WorldID, Error))
		{
			UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelLoader: Auto-mounted cached level %s"), *WorldID);
		}
		else
		{
			UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWLevelLoader: Failed to auto-mount %s: %s"), *PakFile, *Error);
		}
	}
}

bool UUWLevelLoader::MountPakFile(const FString& PakFilePath, const FString& MountPoint)
{
	FPakPlatformFile* PakFileMgr = static_cast<FPakPlatformFile*>(
		FPlatformFileManager::Get().FindPlatformFile(TEXT("PakFile")));

	if (!PakFileMgr)
	{
		// PakFile platform not available (likely development build)
		UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWLevelLoader: PakFile platform not available"));

		// In development, we can still work with loose files
		// The assets should be accessible if the PAK was extracted to the mount point
		return true;
	}

	// Mount the PAK file
	const int32 PakOrder = 100 + MountOrder.Num(); // Higher priority than base game
	const bool bMounted = PakFileMgr->Mount(*PakFilePath, PakOrder, *MountPoint);

	if (!bMounted)
	{
		UE_LOG(LogUEWorldsGameplay, Error, TEXT("UWLevelLoader: Failed to mount %s"), *PakFilePath);
		return false;
	}

	return true;
}

bool UUWLevelLoader::UnmountPakFile(const FString& PakFilePath)
{
	FPakPlatformFile* PakFileMgr = static_cast<FPakPlatformFile*>(
		FPlatformFileManager::Get().FindPlatformFile(TEXT("PakFile")));

	if (!PakFileMgr)
	{
		return true;
	}

	return PakFileMgr->Unmount(*PakFilePath);
}

bool UUWLevelLoader::ReadManifestForPak(const FString& PakFilePath, FUWPackageManifest& OutManifest)
{
	// Manifest should be in same directory as PAK
	FString ManifestPath = FPaths::GetPath(PakFilePath) / TEXT("manifest.json");

	UUWLevelPackager* Packager = UUWLevelPackager::Get(GetWorld());
	if (Packager)
	{
		return Packager->ReadPackageManifest(PakFilePath, OutManifest);
	}

	// Fallback: read manifest directly
	FString JsonContent;
	if (!FFileHelper::LoadFileToString(JsonContent, *ManifestPath))
	{
		return false;
	}

	TSharedPtr<FJsonObject> JsonObj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonContent);
	if (!FJsonSerializer::Deserialize(Reader, JsonObj) || !JsonObj.IsValid())
	{
		return false;
	}

	OutManifest.FormatVersion = static_cast<int32>(JsonObj->GetNumberField(TEXT("format_version")));
	OutManifest.WorldInfo.WorldID = JsonObj->GetStringField(TEXT("world_id"));
	OutManifest.WorldInfo.WorldName = FText::FromString(JsonObj->GetStringField(TEXT("world_name")));
	OutManifest.WorldInfo.Description = FText::FromString(JsonObj->GetStringField(TEXT("description")));
	OutManifest.WorldInfo.Version = JsonObj->GetStringField(TEXT("version"));
	OutManifest.MainLevelPath = JsonObj->GetStringField(TEXT("main_level"));
	OutManifest.PackageHash = JsonObj->GetStringField(TEXT("package_hash"));
	OutManifest.PackageSize = static_cast<int64>(JsonObj->GetNumberField(TEXT("package_size")));

	return true;
}

FString UUWLevelLoader::GenerateMountPoint(const FString& WorldID) const
{
	// Mount user content under /UserContent/WorldID/
	return FString::Printf(TEXT("../../../UserContent/%s/"), *WorldID);
}

bool UUWLevelLoader::ValidatePakStructure(const FString& PakFilePath, FString& OutError)
{
	// Check file exists
	if (!IFileManager::Get().FileExists(*PakFilePath))
	{
		OutError = TEXT("PAK file not found");
		return false;
	}

	// Check manifest exists
	FString ManifestPath = FPaths::GetPath(PakFilePath) / TEXT("manifest.json");
	if (!IFileManager::Get().FileExists(*ManifestPath))
	{
		OutError = TEXT("Package manifest not found");
		return false;
	}

	// Check file size (shouldn't be empty)
	int64 FileSize = IFileManager::Get().FileSize(*PakFilePath);
	if (FileSize <= 0)
	{
		OutError = TEXT("PAK file is empty");
		return false;
	}

	return true;
}
