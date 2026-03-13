// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UObject/NoExportTypes.h"
#include "Metaverse/UWMetaverseTypes.h"
#include "UWLevelPackager.generated.h"

UENUM(BlueprintType)
enum class EUWPackageStatus : uint8
{
	Idle,
	Collecting,
	Packaging,
	Compressing,
	Verifying,
	Complete,
	Failed
};

USTRUCT(BlueprintType)
struct FUWLevelPackageInfo
{
	GENERATED_BODY()

	/** Level name (asset name) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString LevelName;

	/** Level path in content browser */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FSoftObjectPath LevelPath;

	/** World info for the level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FUWWorldInfo WorldInfo;

	/** Additional assets to include */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FSoftObjectPath> AdditionalAssets;

	/** Dependencies to exclude (already in base game) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> ExcludedPaths;

	/** Include all referenced assets automatically */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bIncludeReferences = true;

	/** Compress the package */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bCompress = true;

	/** Sign the package with hash */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bSignPackage = true;
};

USTRUCT(BlueprintType)
struct FUWPackageProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	EUWPackageStatus Status = EUWPackageStatus::Idle;

	UPROPERTY(BlueprintReadOnly)
	float Progress = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	FString StatusMessage;

	UPROPERTY(BlueprintReadOnly)
	int32 TotalAssets = 0;

	UPROPERTY(BlueprintReadOnly)
	int32 ProcessedAssets = 0;

	UPROPERTY(BlueprintReadOnly)
	FString ErrorMessage;
};

USTRUCT(BlueprintType)
struct FUWPackageResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	bool bSuccess = false;

	/** Path to created PAK file */
	UPROPERTY(BlueprintReadOnly)
	FString PakFilePath;

	/** Path to manifest file */
	UPROPERTY(BlueprintReadOnly)
	FString ManifestPath;

	/** Path to thumbnail */
	UPROPERTY(BlueprintReadOnly)
	FString ThumbnailPath;

	/** File size in bytes */
	UPROPERTY(BlueprintReadOnly)
	int64 FileSize = 0;

	/** SHA256 hash of the package */
	UPROPERTY(BlueprintReadOnly)
	FString PackageHash;

	/** List of included assets */
	UPROPERTY(BlueprintReadOnly)
	TArray<FString> IncludedAssets;

	UPROPERTY(BlueprintReadOnly)
	FString ErrorMessage;
};

USTRUCT(BlueprintType)
struct FUWPackageManifest
{
	GENERATED_BODY()

	/** Package format version */
	UPROPERTY(BlueprintReadOnly)
	int32 FormatVersion = 1;

	/** World info */
	UPROPERTY(BlueprintReadOnly)
	FUWWorldInfo WorldInfo;

	/** Main level asset path */
	UPROPERTY(BlueprintReadOnly)
	FString MainLevelPath;

	/** Package hash */
	UPROPERTY(BlueprintReadOnly)
	FString PackageHash;

	/** Required game version */
	UPROPERTY(BlueprintReadOnly)
	FString RequiredGameVersion;

	/** Asset list */
	UPROPERTY(BlueprintReadOnly)
	TArray<FString> Assets;

	/** Creation timestamp */
	UPROPERTY(BlueprintReadOnly)
	FDateTime CreatedAt;

	/** Package size */
	UPROPERTY(BlueprintReadOnly)
	int64 PackageSize = 0;
};

// Delegates
DECLARE_DYNAMIC_DELEGATE_OneParam(FUWPackageProgressDelegate, const FUWPackageProgress&, Progress);
DECLARE_DYNAMIC_DELEGATE_OneParam(FUWPackageCompleteDelegate, const FUWPackageResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWPackagerProgressEvent, const FUWPackageProgress&, Progress);

/**
 * UWLevelPackager - Handles packaging levels into PAK files for distribution.
 * Collects level assets, dependencies, generates manifest, and creates compressed PAK files.
 */
UCLASS(BlueprintType)
class UEWORLDSGAMEPLAY_API UUWLevelPackager : public UObject
{
	GENERATED_BODY()

public:
	UUWLevelPackager();

	// ========== Singleton Access ==========

	/** Get the level packager singleton */
	UFUNCTION(BlueprintPure, Category = "UW LevelPackager", meta = (WorldContext = "WorldContextObject"))
	static UUWLevelPackager* Get(UObject* WorldContextObject);

	// ========== Configuration ==========

	/** Output directory for packages */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LevelPackager|Config")
	FString OutputDirectory;

	/** Paths that are always excluded from packages (base game content) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW LevelPackager|Config")
	TArray<FString> GlobalExcludePaths;

	/** UnrealPak executable path (auto-detected) */
	UPROPERTY(BlueprintReadOnly, Category = "UW LevelPackager|Config")
	FString UnrealPakPath;

	// ========== Packaging ==========

	/** Package a level asynchronously */
	UFUNCTION(BlueprintCallable, Category = "UW LevelPackager")
	void PackageLevel(const FUWLevelPackageInfo& PackageInfo,
		const FUWPackageProgressDelegate& OnProgress,
		const FUWPackageCompleteDelegate& OnComplete);

	/** Package a level (blocking) */
	UFUNCTION(BlueprintCallable, Category = "UW LevelPackager")
	FUWPackageResult PackageLevelSync(const FUWLevelPackageInfo& PackageInfo);

	/** Cancel current packaging operation */
	UFUNCTION(BlueprintCallable, Category = "UW LevelPackager")
	void CancelPackaging();

	/** Check if currently packaging */
	UFUNCTION(BlueprintPure, Category = "UW LevelPackager")
	bool IsPackaging() const { return CurrentProgress.Status != EUWPackageStatus::Idle &&
		CurrentProgress.Status != EUWPackageStatus::Complete &&
		CurrentProgress.Status != EUWPackageStatus::Failed; }

	/** Get current progress */
	UFUNCTION(BlueprintPure, Category = "UW LevelPackager")
	FUWPackageProgress GetCurrentProgress() const { return CurrentProgress; }

	// ========== Validation ==========

	/** Validate a level can be packaged */
	UFUNCTION(BlueprintCallable, Category = "UW LevelPackager")
	bool ValidateLevelForPackaging(const FSoftObjectPath& LevelPath, FString& OutError);

	/** Get all asset dependencies for a level */
	UFUNCTION(BlueprintCallable, Category = "UW LevelPackager")
	TArray<FSoftObjectPath> GetLevelDependencies(const FSoftObjectPath& LevelPath);

	/** Estimate package size */
	UFUNCTION(BlueprintCallable, Category = "UW LevelPackager")
	int64 EstimatePackageSize(const FUWLevelPackageInfo& PackageInfo);

	// ========== Manifest ==========

	/** Read manifest from a package */
	UFUNCTION(BlueprintCallable, Category = "UW LevelPackager")
	bool ReadPackageManifest(const FString& PakPath, FUWPackageManifest& OutManifest);

	/** Verify package integrity */
	UFUNCTION(BlueprintCallable, Category = "UW LevelPackager")
	bool VerifyPackageIntegrity(const FString& PakPath);

	// ========== Thumbnail ==========

	/** Capture thumbnail for level */
	UFUNCTION(BlueprintCallable, Category = "UW LevelPackager")
	bool CaptureLevelThumbnail(const FSoftObjectPath& LevelPath, const FString& OutputPath);

	// ========== Events ==========

	/** Progress event */
	UPROPERTY(BlueprintAssignable, Category = "UW LevelPackager|Events")
	FUWPackagerProgressEvent OnProgressChanged;

protected:
	/** Current packaging progress */
	FUWPackageProgress CurrentProgress;

	/** Current callbacks */
	FUWPackageProgressDelegate CurrentProgressCallback;
	FUWPackageCompleteDelegate CurrentCompleteCallback;

	/** Is cancellation requested */
	bool bCancelRequested = false;

	/** Singleton instance */
	static TWeakObjectPtr<UUWLevelPackager> Instance;

	/** Find UnrealPak executable */
	FString FindUnrealPakPath() const;

	/** Collect all assets for packaging */
	TArray<FString> CollectAssetsForPackaging(const FUWLevelPackageInfo& PackageInfo);

	/** Filter out excluded assets */
	TArray<FString> FilterExcludedAssets(const TArray<FString>& Assets, const FUWLevelPackageInfo& PackageInfo);

	/** Create response file for UnrealPak */
	bool CreateResponseFile(const TArray<FString>& Assets, const FString& ResponseFilePath);

	/** Run UnrealPak */
	bool RunUnrealPak(const FString& ResponseFile, const FString& OutputPakPath, bool bCompress);

	/** Generate package manifest */
	bool GenerateManifest(const FUWLevelPackageInfo& PackageInfo, const TArray<FString>& Assets,
		const FString& PakPath, FUWPackageManifest& OutManifest);

	/** Calculate file hash */
	FString CalculateFileHash(const FString& FilePath) const;

	/** Update progress */
	void UpdateProgress(EUWPackageStatus Status, float Progress, const FString& Message);

	/** Complete packaging */
	void CompletePackaging(const FUWPackageResult& Result);
};
