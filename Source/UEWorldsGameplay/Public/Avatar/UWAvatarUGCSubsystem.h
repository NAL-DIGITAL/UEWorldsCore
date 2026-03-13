// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWAvatarUGCTypes.h"
#include "UWAvatarUGCSubsystem.generated.h"

class USkeletalMesh;
class UTexture2D;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarValidationComplete, const FUWAvatarValidationResult&, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarUploadProgress, const FUWAvatarUploadProgress&, Progress);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarUploadComplete, const FString&, AvatarID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarUploadFailed, const FText&, ErrorMessage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarDownloadComplete, const FString&, AvatarID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnAvatarSearchComplete, const FUWAvatarSearchResults&, Results);

/**
 * UWAvatarUGCSubsystem - User Generated Content avatar system
 * Similar to VRChat's avatar upload system
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWAvatarUGCSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

	// --- Validation ---

	// Validate a skeletal mesh for avatar use
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	FUWAvatarValidationResult ValidateAvatarMesh(USkeletalMesh* Mesh);

	// Validate an avatar blueprint
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	FUWAvatarValidationResult ValidateAvatarBlueprint(TSubclassOf<AActor> AvatarClass);

	// Get performance rating for value
	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	EUWAvatarPerformanceRating GetRatingForTriangles(int32 Count) const;

	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	EUWAvatarPerformanceRating GetRatingForBones(int32 Count) const;

	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	EUWAvatarPerformanceRating GetRatingForMaterials(int32 Count) const;

	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	EUWAvatarPerformanceRating GetRatingForTextures(float MemoryMB) const;

	// Get performance limits
	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	FUWAvatarPerformanceLimits GetPerformanceLimits() const { return PerformanceLimits; }

	// Get rating display name
	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	FText GetRatingDisplayName(EUWAvatarPerformanceRating Rating) const;

	// Get rating color
	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	FLinearColor GetRatingColor(EUWAvatarPerformanceRating Rating) const;

	// --- Upload ---

	// Begin avatar upload process
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool BeginAvatarUpload(USkeletalMesh* Mesh, const FUWUGCAvatarMetadata& Metadata);

	// Begin avatar blueprint upload
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool BeginAvatarBlueprintUpload(TSubclassOf<AActor> AvatarClass, const FUWUGCAvatarMetadata& Metadata);

	// Cancel current upload
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	void CancelUpload();

	// Get current upload progress
	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	FUWAvatarUploadProgress GetUploadProgress() const { return CurrentUploadProgress; }

	// Is upload in progress
	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	bool IsUploadInProgress() const;

	// --- My Avatars ---

	// Get my uploaded avatars
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	TArray<FUWUGCAvatarMetadata> GetMyUploadedAvatars() const;

	// Get my favorited avatars
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	TArray<FUWUGCAvatarMetadata> GetMyFavoritedAvatars() const;

	// Update avatar metadata
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool UpdateAvatarMetadata(const FString& AvatarID, const FUWUGCAvatarMetadata& Metadata);

	// Delete uploaded avatar
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool DeleteUploadedAvatar(const FString& AvatarID);

	// Set avatar visibility
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool SetAvatarVisibility(const FString& AvatarID, EUWAvatarVisibility Visibility);

	// --- Browse & Search ---

	// Search public avatars
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	void SearchAvatars(const FUWAvatarSearchFilters& Filters);

	// Get featured avatars
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	void GetFeaturedAvatars();

	// Get popular avatars
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	void GetPopularAvatars(int32 Count = 20);

	// Get recent avatars
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	void GetRecentAvatars(int32 Count = 20);

	// Get avatar by ID
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool GetAvatarMetadata(const FString& AvatarID, FUWUGCAvatarMetadata& OutMetadata) const;

	// --- Download & Use ---

	// Download avatar for use
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool DownloadAvatar(const FString& AvatarID);

	// Is avatar downloaded
	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	bool IsAvatarDownloaded(const FString& AvatarID) const;

	// Get downloaded avatar mesh
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	USkeletalMesh* GetDownloadedAvatarMesh(const FString& AvatarID);

	// Clear downloaded avatar cache
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	void ClearDownloadCache();

	// Get cache size (MB)
	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	float GetCacheSizeMB() const;

	// --- Favorites ---

	// Add avatar to favorites
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool AddToFavorites(const FString& AvatarID);

	// Remove from favorites
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool RemoveFromFavorites(const FString& AvatarID);

	// Is avatar favorited
	UFUNCTION(BlueprintPure, Category = "Avatar|UGC")
	bool IsAvatarFavorited(const FString& AvatarID) const;

	// --- Reporting ---

	// Report avatar for moderation
	UFUNCTION(BlueprintCallable, Category = "Avatar|UGC")
	bool ReportAvatar(const FString& AvatarID, const FString& Reason);

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Avatar|UGC|Events")
	FOnAvatarValidationComplete OnAvatarValidationComplete;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|UGC|Events")
	FOnAvatarUploadProgress OnAvatarUploadProgress;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|UGC|Events")
	FOnAvatarUploadComplete OnAvatarUploadComplete;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|UGC|Events")
	FOnAvatarUploadFailed OnAvatarUploadFailed;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|UGC|Events")
	FOnAvatarDownloadComplete OnAvatarDownloadComplete;

	UPROPERTY(BlueprintAssignable, Category = "Avatar|UGC|Events")
	FOnAvatarSearchComplete OnAvatarSearchComplete;

protected:
	// Performance limits
	UPROPERTY()
	FUWAvatarPerformanceLimits PerformanceLimits;

	// My uploaded avatars cache
	UPROPERTY()
	TArray<FUWUGCAvatarMetadata> MyUploadedAvatars;

	// Favorited avatar IDs
	UPROPERTY()
	TArray<FString> FavoritedAvatarIDs;

	// Downloaded avatars metadata cache
	UPROPERTY()
	TMap<FString, FUWUGCAvatarMetadata> AvatarMetadataCache;

	// Current upload progress
	UPROPERTY()
	FUWAvatarUploadProgress CurrentUploadProgress;

	// Current upload metadata
	FUWUGCAvatarMetadata CurrentUploadMetadata;

	// Mesh being uploaded
	UPROPERTY()
	TWeakObjectPtr<USkeletalMesh> UploadingMesh;

	// Downloaded avatar meshes
	UPROPERTY()
	TMap<FString, USkeletalMesh*> DownloadedMeshes;

	// Calculate performance stats for mesh
	FUWAvatarPerformanceStats CalculatePerformanceStats(USkeletalMesh* Mesh);

	// Calculate texture memory usage
	float CalculateTextureMemory(USkeletalMesh* Mesh);

	// Validate skeleton structure
	bool ValidateSkeleton(USkeletalMesh* Mesh, TArray<FUWAvatarValidationMessage>& OutMessages);

	// Create avatar package for upload
	bool CreateAvatarPackage(USkeletalMesh* Mesh, const FString& PackagePath);

	// Generate thumbnail
	UTexture2D* GenerateThumbnail(USkeletalMesh* Mesh);

	// Upload package to server
	void UploadPackageToServer(const FString& PackagePath, const FUWUGCAvatarMetadata& Metadata);

	// Handle upload completion
	void OnUploadCompleted(bool bSuccess, const FString& AvatarID, const FText& ErrorMessage);

	// Load/Save
	void LoadData();
	void SaveData();

	// Get local player ID
	FString GetLocalPlayerID() const;
};
