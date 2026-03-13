// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Metaverse/UWMetaverseTypes.h"
#include "UWLevelService.generated.h"

class UVaRestRequestJSON;
class UVaRestJsonObject;

UENUM(BlueprintType)
enum class EUWLevelSearchSort : uint8
{
	Recent,
	Popular,
	Rating,
	PlayerCount,
	Name
};

USTRUCT(BlueprintType)
struct FUWLevelSearchParams
{
	GENERATED_BODY()

	/** Search query (name, description) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Query;

	/** Filter by tags */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FString> Tags;

	/** Filter by creator */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString CreatorID;

	/** Sort order */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EUWLevelSearchSort SortBy = EUWLevelSearchSort::Recent;

	/** Descending order */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bDescending = true;

	/** Results per page */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "1", ClampMax = "100"))
	int32 PageSize = 20;

	/** Page number (0-indexed) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0"))
	int32 Page = 0;

	/** Only show featured levels */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bFeaturedOnly = false;
};

USTRUCT(BlueprintType)
struct FUWLevelSearchResult
{
	GENERATED_BODY()

	/** Found worlds */
	UPROPERTY(BlueprintReadOnly)
	TArray<FUWWorldInfo> Worlds;

	/** Total results count */
	UPROPERTY(BlueprintReadOnly)
	int32 TotalCount = 0;

	/** Current page */
	UPROPERTY(BlueprintReadOnly)
	int32 Page = 0;

	/** Total pages */
	UPROPERTY(BlueprintReadOnly)
	int32 TotalPages = 0;
};

USTRUCT(BlueprintType)
struct FUWLevelUploadParams
{
	GENERATED_BODY()

	/** Level info */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FUWWorldInfo WorldInfo;

	/** Path to the PAK file */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString PakFilePath;

	/** Thumbnail image path */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString ThumbnailPath;

	/** Is this an update to existing level */
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bIsUpdate = false;
};

USTRUCT(BlueprintType)
struct FUWLevelDownloadProgress
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FString WorldID;

	UPROPERTY(BlueprintReadOnly)
	int64 BytesDownloaded = 0;

	UPROPERTY(BlueprintReadOnly)
	int64 TotalBytes = 0;

	UPROPERTY(BlueprintReadOnly)
	float Progress = 0.0f;

	UPROPERTY(BlueprintReadOnly)
	bool bIsComplete = false;

	UPROPERTY(BlueprintReadOnly)
	bool bHasError = false;

	UPROPERTY(BlueprintReadOnly)
	FString ErrorMessage;
};

// Delegates
DECLARE_DYNAMIC_DELEGATE_TwoParams(FUWLevelSearchDelegate, bool, bSuccess, const FUWLevelSearchResult&, Result);
DECLARE_DYNAMIC_DELEGATE_TwoParams(FUWLevelInfoDelegate, bool, bSuccess, const FUWWorldInfo&, WorldInfo);
DECLARE_DYNAMIC_DELEGATE_TwoParams(FUWLevelUploadDelegate, bool, bSuccess, const FString&, WorldID);
DECLARE_DYNAMIC_DELEGATE_OneParam(FUWLevelDownloadProgressDelegate, const FUWLevelDownloadProgress&, Progress);
DECLARE_DYNAMIC_DELEGATE_TwoParams(FUWLevelDownloadCompleteDelegate, bool, bSuccess, const FString&, LocalPath);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLevelServiceSearchComplete, bool, bSuccess, const FUWLevelSearchResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWLevelServiceDownloadProgress, const FUWLevelDownloadProgress&, Progress);

/**
 * UWLevelService - Game instance subsystem for level browsing, uploading, and downloading.
 * Handles communication with backend API for level management.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWLevelService : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ========== Configuration ==========

	/** Set the base URL for API */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Config")
	void SetAPIBaseURL(const FString& URL);

	/** Set the authentication token */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Config")
	void SetAuthToken(const FString& Token);

	/** Get the base URL */
	UFUNCTION(BlueprintPure, Category = "UW LevelService|Config")
	FString GetAPIBaseURL() const { return APIBaseURL; }

	// ========== Search & Browse ==========

	/** Search for levels */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Search")
	void SearchLevels(const FUWLevelSearchParams& Params, const FUWLevelSearchDelegate& Callback);

	/** Get featured levels */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Search")
	void GetFeaturedLevels(int32 Count, const FUWLevelSearchDelegate& Callback);

	/** Get level info by ID */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Search")
	void GetLevelInfo(const FString& WorldID, const FUWLevelInfoDelegate& Callback);

	/** Get levels by creator */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Search")
	void GetLevelsByCreator(const FString& CreatorID, int32 Page, const FUWLevelSearchDelegate& Callback);

	// ========== Upload ==========

	/** Upload a level */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Upload")
	void UploadLevel(const FUWLevelUploadParams& Params, const FUWLevelUploadDelegate& Callback);

	/** Delete a level (creator only) */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Upload")
	void DeleteLevel(const FString& WorldID, const FUWLevelUploadDelegate& Callback);

	/** Update level info (without re-uploading PAK) */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Upload")
	void UpdateLevelInfo(const FString& WorldID, const FUWWorldInfo& NewInfo, const FUWLevelInfoDelegate& Callback);

	// ========== Download ==========

	/** Download a level */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Download")
	void DownloadLevel(const FString& WorldID, const FUWLevelDownloadProgressDelegate& OnProgress,
		const FUWLevelDownloadCompleteDelegate& OnComplete);

	/** Cancel a download */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Download")
	void CancelDownload(const FString& WorldID);

	/** Check if level is cached locally */
	UFUNCTION(BlueprintPure, Category = "UW LevelService|Download")
	bool IsLevelCached(const FString& WorldID) const;

	/** Get cached level path */
	UFUNCTION(BlueprintPure, Category = "UW LevelService|Download")
	FString GetCachedLevelPath(const FString& WorldID) const;

	/** Clear cached level */
	UFUNCTION(BlueprintCallable, Category = "UW LevelService|Download")
	void ClearCachedLevel(const FString& WorldID);

	/** Get download progress */
	UFUNCTION(BlueprintPure, Category = "UW LevelService|Download")
	FUWLevelDownloadProgress GetDownloadProgress(const FString& WorldID) const;

	// ========== Events ==========

	/** Called when a search completes */
	UPROPERTY(BlueprintAssignable, Category = "UW LevelService|Events")
	FUWLevelServiceSearchComplete OnSearchComplete;

	/** Called during download progress */
	UPROPERTY(BlueprintAssignable, Category = "UW LevelService|Events")
	FUWLevelServiceDownloadProgress OnDownloadProgress;

protected:
	/** API base URL */
	UPROPERTY()
	FString APIBaseURL = TEXT("https://api.nalworlds.com/v1");

	/** Authentication token */
	UPROPERTY()
	FString AuthToken;

	/** Cache directory */
	FString CacheDirectory;

	/** Active downloads */
	TMap<FString, TSharedPtr<struct FUWActiveDownload>> ActiveDownloads;

	/** Cached level manifest */
	TMap<FString, FString> CachedLevelPaths;

	/** Create HTTP request with auth headers */
	UVaRestRequestJSON* CreateRequest() const;

	/** Parse world info from JSON */
	FUWWorldInfo ParseWorldInfo(UVaRestJsonObject* JsonObj) const;

	/** Parse search result from JSON */
	FUWLevelSearchResult ParseSearchResult(UVaRestJsonObject* JsonObj) const;

	/** Get cache path for world */
	FString GetCachePath(const FString& WorldID) const;

	/** Load cache manifest */
	void LoadCacheManifest();

	/** Save cache manifest */
	void SaveCacheManifest();

	/** Handle search response */
	void OnSearchResponse(UVaRestRequestJSON* Request, FUWLevelSearchDelegate Callback);

	/** Handle level info response */
	void OnLevelInfoResponse(UVaRestRequestJSON* Request, FUWLevelInfoDelegate Callback);

	/** Handle upload response */
	void OnUploadResponse(UVaRestRequestJSON* Request, FUWLevelUploadDelegate Callback);

	/** Handle download chunk received */
	void HandleDownloadProgress(const FString& WorldID, int64 BytesReceived, int64 TotalBytes);

	/** Handle download complete */
	void OnDownloadComplete(const FString& WorldID, bool bSuccess, const FString& LocalPath, const FString& Error);

	/** Start the actual download after getting level info */
	void StartDownloadAfterInfoFetch(bool bSuccess, const FUWWorldInfo& Info, const FString& WorldID);
};
