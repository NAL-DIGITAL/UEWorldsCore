// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Avatar/UWAvatarProfileTypes.h"
#include "UWAvatarImporter.generated.h"

class UVrmAssetListObject;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnAvatarImportComplete, bool, bSuccess, const FString&, ErrorMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarImportProgress, float, Progress);

/**
 * Handles VRM file loading, metadata extraction, IKRetargeter setup, and cache management.
 */
UCLASS(BlueprintType)
class UWAVATAR_API UUWAvatarImporter : public UObject
{
	GENERATED_BODY()

public:
	/** Import a VRM file. Fires OnImportComplete when done. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Import")
	void ImportVRMFile(const FString& FilePath);

	/** Check if a VRM with this hash is already cached. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Import")
	bool IsCached(const FString& SourceHash) const;

	/** Load cached import data (skips VRM loading if cached). */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Import")
	bool LoadFromCache(const FString& SourceHash);

	/** Get the imported skeletal mesh (valid after successful import). */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Import")
	USkeletalMesh* GetImportedMesh() const { return ImportedMesh; }

	/** Get import metadata (slot mapping, morph names, default colors). */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Import")
	const FUWAvatarImportMetadata& GetMetadata() const { return Metadata; }

	/** Get the VRM asset list (full VRM4U output). */
	UVrmAssetListObject* GetVrmAssetList() const { return VrmAssetList; }

	/** Get cached IKRetargeter asset. */
	UObject* GetCachedRetargeter() const { return CachedRetargeter; }

	/** Delete cached data for a given hash. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Import")
	void ClearCache(const FString& SourceHash);

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Import")
	FOnAvatarImportComplete OnImportComplete;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Import")
	FOnAvatarImportProgress OnImportProgress;

private:
	/** Compute SHA1 hash of file at path. */
	static FString ComputeFileHash(const FString& FilePath);

	/** Extract metadata from loaded VRM asset list. */
	void ExtractMetadata();

	/** Setup IKRetargeter for VRM->ALS animation retargeting. */
	void SetupRetargeting();

	/** Save imported data to cache directory. */
	void SaveToCache();

	/** Get cache directory for a given hash. */
	static FString GetCacheDir(const FString& Hash);

	UPROPERTY()
	TObjectPtr<UVrmAssetListObject> VrmAssetList;

	UPROPERTY()
	TObjectPtr<USkeletalMesh> ImportedMesh;

	UPROPERTY()
	TObjectPtr<UObject> CachedRetargeter;

	FUWAvatarImportMetadata Metadata;
	FString CurrentFilePath;
	FString CurrentHash;
};
