// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Avatar/UWAvatarProfileTypes.h"
#include "Interfaces/IHttpRequest.h"
#include "UWAvatarSyncClient.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSyncComplete, bool, bSuccess, const FString&, Message);

/**
 * HTTP sync client for avatar profiles with worlds-service.
 * Optimistic concurrency with LWW merge on conflict.
 */
UCLASS(BlueprintType)
class UWAVATAR_API UUWAvatarSyncClient : public UObject
{
	GENERATED_BODY()

public:
	/** Set the server base URL (e.g., http://localhost:8000). */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Sync")
	void SetServerURL(const FString& URL) { ServerBaseURL = URL; }

	/** Set auth token for API requests. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Sync")
	void SetAuthToken(const FString& Token) { AuthToken = Token; }

	/** Full reconciliation: compare local vs server, sync both ways. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Sync")
	void Reconcile(const TArray<FUWAvatarProfile>& LocalProfiles);

	/** Upload a single profile. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Sync")
	void UploadProfile(const FUWAvatarProfile& Profile);

	/** Request presigned URL for VRM file upload. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Sync")
	void UploadVRM(const FString& FilePath, const FString& SourceHash);

	/** Download VRM file by hash. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Sync")
	void DownloadVRM(const FString& SourceHash, const FString& DestPath);

	/** Get profiles that were downloaded from the server during the last reconcile. */
	UFUNCTION(BlueprintCallable, Category = "Avatar|Sync")
	TArray<FUWAvatarProfile> GetDownloadedProfiles() const { return DownloadedProfiles; }

	UPROPERTY(BlueprintAssignable, Category = "Avatar|Sync")
	FOnSyncComplete OnSyncComplete;

private:
	FString ServerBaseURL;
	FString AuthToken;

	/** Create HTTP request with auth headers. */
	TSharedRef<IHttpRequest> CreateRequest(const FString& Verb, const FString& Endpoint) const;

	void OnReconcileResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess);
	void OnUploadProfileResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess);
	void OnConflictFetchResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess,
		FUWAvatarProfile LocalProfile);
	void OnUploadVRMPresignResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess,
		FString FilePath);
	void OnUploadVRMToS3Response(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess);
	void OnDownloadVRMPresignResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess,
		FString DestPath);
	void OnDownloadVRMFileResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess,
		FString DestPath);

	/** Resolve conflict: LWW by LastModified. */
	FUWAvatarProfile ResolveConflict(const FUWAvatarProfile& Local, const FUWAvatarProfile& Server);

	/** Serialize profile to JSON string. */
	FString ProfileToJsonString(const FUWAvatarProfile& Profile) const;

	/** Deserialize profile from JSON object. */
	bool JsonObjectToProfile(const TSharedPtr<FJsonObject>& JsonObject, FUWAvatarProfile& OutProfile) const;

	/** Download a profile from the server by ID and notify via OnProfileDownloaded. */
	void DownloadProfile(const FString& ProfileID);

	/** Handler for profile download response */
	void OnDownloadProfileResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSuccess);

	/** Profiles waiting for reconcile */
	TArray<FUWAvatarProfile> PendingLocalProfiles;

	/** Profiles downloaded from server during reconcile */
	TArray<FUWAvatarProfile> DownloadedProfiles;

	/** Track outstanding reconcile operations */
	int32 PendingReconcileOps = 0;
	int32 ReconcileSuccessCount = 0;
	int32 ReconcileFailCount = 0;
	void CheckReconcileComplete();
};
