// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "UWAvatarTypes.h"
#include "UWAvatarUGCTypes.generated.h"

// Avatar performance rating (like VRChat)
UENUM(BlueprintType)
enum class EUWAvatarPerformanceRating : uint8
{
	Excellent,      // Very optimized, minimal impact
	Good,           // Well optimized
	Medium,         // Moderate impact
	Poor,           // High impact
	VeryPoor        // Unoptimized, may cause issues
};

// Avatar validation status
UENUM(BlueprintType)
enum class EUWAvatarValidationStatus : uint8
{
	NotValidated,
	Validating,
	Valid,
	Invalid,
	Warning,         // Valid but has warnings
	Error
};

// Avatar upload status
UENUM(BlueprintType)
enum class EUWAvatarUploadStatus : uint8
{
	None,
	Preparing,       // Gathering assets
	Validating,      // Running validation
	Packaging,       // Creating package
	Uploading,       // Uploading to server
	Processing,      // Server processing
	Complete,
	Failed
};

// Avatar visibility
UENUM(BlueprintType)
enum class EUWAvatarVisibility : uint8
{
	Private,         // Only creator can use
	FriendsOnly,     // Friends can clone/use
	Public           // Anyone can use
};

// Validation error/warning
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarValidationMessage
{
	GENERATED_BODY()

	// Is this an error (vs warning)
	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	bool bIsError = false;

	// Category (Mesh, Material, Bone, etc.)
	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FName Category;

	// Short title
	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FText Title;

	// Detailed message
	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FText Message;

	// Current value
	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FString CurrentValue;

	// Limit/expected value
	UPROPERTY(BlueprintReadOnly, Category = "Avatar")
	FString LimitValue;
};

// Performance limits for avatars
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarPerformanceLimits
{
	GENERATED_BODY()

	// Triangle count limits by rating
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TrianglesExcellent = 7500;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TrianglesGood = 15000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TrianglesMedium = 32000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TrianglesPoor = 70000;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TrianglesMax = 150000;

	// Bone count limits
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 BonesExcellent = 75;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 BonesGood = 150;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 BonesMedium = 256;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 BonesPoor = 400;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 BonesMax = 512;

	// Material count limits
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 MaterialsExcellent = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 MaterialsGood = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 MaterialsMedium = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 MaterialsPoor = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 MaterialsMax = 32;

	// Texture memory limits (MB)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TextureMemoryExcellent = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TextureMemoryGood = 25;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TextureMemoryMedium = 75;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TextureMemoryPoor = 150;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 TextureMemoryMax = 256;

	// Skinned mesh count
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 SkinnedMeshesExcellent = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 SkinnedMeshesGood = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 SkinnedMeshesMedium = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 SkinnedMeshesPoor = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 SkinnedMeshesMax = 16;

	// Particle system limits
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 ParticleSystemsExcellent = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 ParticleSystemsGood = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 ParticleSystemsMedium = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 ParticleSystemsPoor = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 ParticleSystemsMax = 32;

	// Physics bones/colliders
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 PhysicsBonesExcellent = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 PhysicsBonesGood = 8;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 PhysicsBonesMedium = 16;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 PhysicsBonesPoor = 32;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Performance")
	int32 PhysicsBonesMax = 64;
};

// Avatar performance stats
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarPerformanceStats
{
	GENERATED_BODY()

	// Triangle count
	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	int32 TriangleCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	EUWAvatarPerformanceRating TriangleRating = EUWAvatarPerformanceRating::Excellent;

	// Bone count
	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	int32 BoneCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	EUWAvatarPerformanceRating BoneRating = EUWAvatarPerformanceRating::Excellent;

	// Material count
	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	int32 MaterialCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	EUWAvatarPerformanceRating MaterialRating = EUWAvatarPerformanceRating::Excellent;

	// Texture memory (MB)
	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	float TextureMemoryMB = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	EUWAvatarPerformanceRating TextureRating = EUWAvatarPerformanceRating::Excellent;

	// Skinned mesh count
	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	int32 SkinnedMeshCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	EUWAvatarPerformanceRating SkinnedMeshRating = EUWAvatarPerformanceRating::Excellent;

	// Particle system count
	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	int32 ParticleSystemCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	EUWAvatarPerformanceRating ParticleRating = EUWAvatarPerformanceRating::Excellent;

	// Physics bone count
	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	int32 PhysicsBoneCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	EUWAvatarPerformanceRating PhysicsRating = EUWAvatarPerformanceRating::Excellent;

	// Overall rating (worst of all categories)
	UPROPERTY(BlueprintReadOnly, Category = "Performance")
	EUWAvatarPerformanceRating OverallRating = EUWAvatarPerformanceRating::Excellent;
};

// Avatar validation result
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarValidationResult
{
	GENERATED_BODY()

	// Validation status
	UPROPERTY(BlueprintReadOnly, Category = "Validation")
	EUWAvatarValidationStatus Status = EUWAvatarValidationStatus::NotValidated;

	// Is avatar valid for upload
	UPROPERTY(BlueprintReadOnly, Category = "Validation")
	bool bCanUpload = false;

	// Performance stats
	UPROPERTY(BlueprintReadOnly, Category = "Validation")
	FUWAvatarPerformanceStats PerformanceStats;

	// Errors
	UPROPERTY(BlueprintReadOnly, Category = "Validation")
	TArray<FUWAvatarValidationMessage> Errors;

	// Warnings
	UPROPERTY(BlueprintReadOnly, Category = "Validation")
	TArray<FUWAvatarValidationMessage> Warnings;

	// Has errors
	bool HasErrors() const { return Errors.Num() > 0; }

	// Has warnings
	bool HasWarnings() const { return Warnings.Num() > 0; }
};

// UGC Avatar metadata (stored on server)
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWUGCAvatarMetadata
{
	GENERATED_BODY()

	// Unique avatar ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString AvatarID;

	// Creator player ID
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString CreatorID;

	// Creator display name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString CreatorName;

	// Avatar name
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString Name;

	// Description
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString Description;

	// Visibility
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	EUWAvatarVisibility Visibility = EUWAvatarVisibility::Private;

	// Performance rating
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	EUWAvatarPerformanceRating PerformanceRating = EUWAvatarPerformanceRating::Medium;

	// Tags
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	TArray<FString> Tags;

	// Thumbnail URL
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString ThumbnailURL;

	// Asset bundle URL
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FString AssetBundleURL;

	// Asset bundle size (bytes)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	int64 AssetBundleSize = 0;

	// Version number
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	int32 Version = 1;

	// Upload timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FDateTime UploadedAt;

	// Last updated timestamp
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	FDateTime UpdatedAt;

	// Download count
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	int32 DownloadCount = 0;

	// Favorite count
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	int32 FavoriteCount = 0;

	// Is featured
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	bool bIsFeatured = false;

	// Is NSFW/age restricted
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	bool bIsAgeRestricted = false;

	// Platform support
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	bool bSupportsPC = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Avatar")
	bool bSupportsQuest = false; // VR standalone

	FUWUGCAvatarMetadata()
		: UploadedAt(FDateTime::Now())
		, UpdatedAt(FDateTime::Now())
	{
	}
};

// Upload progress info
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarUploadProgress
{
	GENERATED_BODY()

	// Current status
	UPROPERTY(BlueprintReadOnly, Category = "Upload")
	EUWAvatarUploadStatus Status = EUWAvatarUploadStatus::None;

	// Status message
	UPROPERTY(BlueprintReadOnly, Category = "Upload")
	FText StatusMessage;

	// Progress percentage (0-100)
	UPROPERTY(BlueprintReadOnly, Category = "Upload")
	float ProgressPercent = 0.0f;

	// Bytes uploaded
	UPROPERTY(BlueprintReadOnly, Category = "Upload")
	int64 BytesUploaded = 0;

	// Total bytes
	UPROPERTY(BlueprintReadOnly, Category = "Upload")
	int64 TotalBytes = 0;

	// Error message (if failed)
	UPROPERTY(BlueprintReadOnly, Category = "Upload")
	FText ErrorMessage;

	// Resulting avatar ID (if successful)
	UPROPERTY(BlueprintReadOnly, Category = "Upload")
	FString ResultAvatarID;
};

// Avatar search filters
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarSearchFilters
{
	GENERATED_BODY()

	// Search query
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	FString SearchQuery;

	// Filter by tags
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	TArray<FString> Tags;

	// Minimum performance rating
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	EUWAvatarPerformanceRating MinPerformanceRating = EUWAvatarPerformanceRating::VeryPoor;

	// Include age restricted
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	bool bIncludeAgeRestricted = false;

	// Platform filter
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	bool bPCOnly = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	bool bQuestOnly = false;

	// Featured only
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	bool bFeaturedOnly = false;

	// Creator ID (for viewing creator's avatars)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	FString CreatorID;

	// Sort by
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	FName SortBy = FName("Popular"); // Popular, Recent, Downloads, Favorites

	// Results per page
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	int32 PageSize = 20;

	// Page offset
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Search")
	int32 PageOffset = 0;
};

// Avatar search results
USTRUCT(BlueprintType)
struct UEWORLDSGAMEPLAY_API FUWAvatarSearchResults
{
	GENERATED_BODY()

	// Results
	UPROPERTY(BlueprintReadOnly, Category = "Search")
	TArray<FUWUGCAvatarMetadata> Avatars;

	// Total results (for pagination)
	UPROPERTY(BlueprintReadOnly, Category = "Search")
	int32 TotalResults = 0;

	// Has more results
	UPROPERTY(BlueprintReadOnly, Category = "Search")
	bool bHasMore = false;
};
