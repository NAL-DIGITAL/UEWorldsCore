// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWLevelPackager.h"
#include "UWLevelLoader.generated.h"

UENUM(BlueprintType)
enum class EUWLevelLoadState : uint8
{
	NotLoaded,
	Mounting,
	Mounted,
	Loading,
	Loaded,
	Failed
};

USTRUCT(BlueprintType)
struct FUWMountedLevel
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FString WorldID;

	UPROPERTY(BlueprintReadOnly)
	FString PakFilePath;

	UPROPERTY(BlueprintReadOnly)
	FString MountPoint;

	UPROPERTY(BlueprintReadOnly)
	FUWPackageManifest Manifest;

	UPROPERTY(BlueprintReadOnly)
	EUWLevelLoadState State = EUWLevelLoadState::NotLoaded;

	UPROPERTY(BlueprintReadOnly)
	bool bIsMounted = false;

	/** Handle for the mounted pak file */
	TSharedPtr<class IPakFile> PakFileHandle;
};

USTRUCT(BlueprintType)
struct FUWLevelLoadProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FString WorldID;

	UPROPERTY(BlueprintReadOnly)
	EUWLevelLoadState State = EUWLevelLoadState::NotLoaded;

	UPROPERTY(BlueprintReadOnly)
	float Progress = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	FString StatusMessage;

	UPROPERTY(BlueprintReadOnly)
	FString ErrorMessage;
};

// Delegates
DECLARE_DYNAMIC_DELEGATE_TwoParams(FUWLevelMountDelegate, bool, bSuccess, const FString&, WorldID);
DECLARE_DYNAMIC_DELEGATE_OneParam(FUWLevelLoadProgressDelegate, const FUWLevelLoadProgress&, Progress);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLevelLoaderMountedEvent, const FString&, WorldID, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLevelLoaderUnmountedEvent, const FString&, WorldID, bool, bSuccess);

/**
 * UWLevelLoader - Handles mounting and loading user-created levels from PAK files.
 * Manages PAK file mounting, asset loading, and level streaming for downloaded content.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWLevelLoader : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Mount/Unmount ==========

	/** Mount a level PAK file */
	UFUNCTION(BlueprintCallable, Category = "UW LevelLoader|Mount")
	void MountLevel(const FString& PakFilePath, const FUWLevelMountDelegate& OnComplete);

	/** Mount a level PAK file (synchronous) */
	UFUNCTION(BlueprintCallable, Category = "UW LevelLoader|Mount")
	bool MountLevelSync(const FString& PakFilePath, FString& OutWorldID, FString& OutError);

	/** Unmount a level */
	UFUNCTION(BlueprintCallable, Category = "UW LevelLoader|Mount")
	bool UnmountLevel(const FString& WorldID);

	/** Unmount all levels */
	UFUNCTION(BlueprintCallable, Category = "UW LevelLoader|Mount")
	void UnmountAllLevels();

	/** Check if a level is mounted */
	UFUNCTION(BlueprintPure, Category = "UW LevelLoader|Mount")
	bool IsLevelMounted(const FString& WorldID) const;

	/** Get mounted level info */
	UFUNCTION(BlueprintPure, Category = "UW LevelLoader|Mount")
	bool GetMountedLevelInfo(const FString& WorldID, FUWMountedLevel& OutInfo) const;

	/** Get all mounted levels */
	UFUNCTION(BlueprintPure, Category = "UW LevelLoader|Mount")
	TArray<FString> GetMountedLevelIDs() const;

	// ========== Level Loading ==========

	/** Load a mounted level (travel to it) */
	UFUNCTION(BlueprintCallable, Category = "UW LevelLoader|Load")
	bool LoadLevel(const FString& WorldID, const FString& Options = TEXT(""));

	/** Get the level path for a mounted world */
	UFUNCTION(BlueprintPure, Category = "UW LevelLoader|Load")
	FString GetLevelPath(const FString& WorldID) const;

	/** Check if a level can be loaded */
	UFUNCTION(BlueprintPure, Category = "UW LevelLoader|Load")
	bool CanLoadLevel(const FString& WorldID, FString& OutError) const;

	// ========== Validation ==========

	/** Verify a PAK file before mounting */
	UFUNCTION(BlueprintCallable, Category = "UW LevelLoader|Validation")
	bool VerifyPakFile(const FString& PakFilePath, FString& OutError);

	/** Check if PAK file is compatible with current game version */
	UFUNCTION(BlueprintCallable, Category = "UW LevelLoader|Validation")
	bool IsCompatibleVersion(const FString& PakFilePath, FString& OutError);

	// ========== Auto-mount ==========

	/** Enable auto-mounting of levels in cache directory */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LevelLoader|Config")
	bool bAutoMountCachedLevels = true;

	/** Scan and mount all cached levels */
	UFUNCTION(BlueprintCallable, Category = "UW LevelLoader|AutoMount")
	void ScanAndMountCachedLevels();

	// ========== Events ==========

	/** Called when a level is mounted */
	UPROPERTY(BlueprintAssignable, Category = "UW LevelLoader|Events")
	FUWLevelLoaderMountedEvent OnLevelMounted;

	/** Called when a level is unmounted */
	UPROPERTY(BlueprintAssignable, Category = "UW LevelLoader|Events")
	FUWLevelLoaderUnmountedEvent OnLevelUnmounted;

protected:
	/** Mounted levels */
	UPROPERTY()
	TMap<FString, FUWMountedLevel> MountedLevels;

	/** Mount order for proper unmounting */
	TArray<FString> MountOrder;

	/** Cache directory path */
	FString CacheDirectory;

	/** Do the actual PAK mounting */
	bool MountPakFile(const FString& PakFilePath, const FString& MountPoint);

	/** Unmount a PAK file */
	bool UnmountPakFile(const FString& PakFilePath);

	/** Read manifest from PAK directory */
	bool ReadManifestForPak(const FString& PakFilePath, FUWPackageManifest& OutManifest);

	/** Generate mount point for a world */
	FString GenerateMountPoint(const FString& WorldID) const;

	/** Validate PAK file structure */
	bool ValidatePakStructure(const FString& PakFilePath, FString& OutError);
};
