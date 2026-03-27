// Copyright NALWorlds Team. All Rights Reserved.

#include "Avatar/UWAvatarUGCSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Misc/FileHelper.h"
#include "HAL/PlatformFileManager.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "JsonObjectConverter.h"

static TAutoConsoleVariable<FString> CVarAvatarServiceUrl(
	TEXT("uw.AvatarServiceUrl"),
	TEXT(""),
	TEXT("Base URL for the avatar upload service (e.g., http://localhost:8000). "
	     "When empty, uploads are simulated locally for development."),
	ECVF_Default);

void UUWAvatarUGCSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// Initialize default performance limits (VRChat-like values)
	PerformanceLimits = FUWAvatarPerformanceLimits();

	LoadData();
}

void UUWAvatarUGCSubsystem::Deinitialize()
{
	SaveData();
	Super::Deinitialize();
}

FUWAvatarValidationResult UUWAvatarUGCSubsystem::ValidateAvatarMesh(USkeletalMesh* Mesh)
{
	FUWAvatarValidationResult Result;
	Result.Status = EUWAvatarValidationStatus::Validating;

	if (!Mesh)
	{
		FUWAvatarValidationMessage Error;
		Error.bIsError = true;
		Error.Category = FName("Mesh");
		Error.Title = NSLOCTEXT("AvatarUGC", "NoMesh", "No Mesh");
		Error.Message = NSLOCTEXT("AvatarUGC", "NoMeshDesc", "No skeletal mesh provided for validation.");
		Result.Errors.Add(Error);
		Result.Status = EUWAvatarValidationStatus::Error;
		Result.bCanUpload = false;
		return Result;
	}

	// Calculate performance stats
	Result.PerformanceStats = CalculatePerformanceStats(Mesh);

	// Validate skeleton
	ValidateSkeleton(Mesh, Result.Errors);

	// Check triangle count
	if (Result.PerformanceStats.TriangleCount > PerformanceLimits.TrianglesMax)
	{
		FUWAvatarValidationMessage Error;
		Error.bIsError = true;
		Error.Category = FName("Triangles");
		Error.Title = NSLOCTEXT("AvatarUGC", "TooManyTris", "Too Many Triangles");
		Error.Message = NSLOCTEXT("AvatarUGC", "TooManyTrisDesc", "Avatar exceeds maximum triangle count.");
		Error.CurrentValue = FString::Printf(TEXT("%d"), Result.PerformanceStats.TriangleCount);
		Error.LimitValue = FString::Printf(TEXT("%d"), PerformanceLimits.TrianglesMax);
		Result.Errors.Add(Error);
	}
	else if (Result.PerformanceStats.TriangleRating >= EUWAvatarPerformanceRating::Poor)
	{
		FUWAvatarValidationMessage Warning;
		Warning.bIsError = false;
		Warning.Category = FName("Triangles");
		Warning.Title = NSLOCTEXT("AvatarUGC", "HighTris", "High Triangle Count");
		Warning.Message = NSLOCTEXT("AvatarUGC", "HighTrisDesc", "Avatar has a high triangle count which may impact performance.");
		Warning.CurrentValue = FString::Printf(TEXT("%d"), Result.PerformanceStats.TriangleCount);
		Warning.LimitValue = FString::Printf(TEXT("< %d for Good"), PerformanceLimits.TrianglesGood);
		Result.Warnings.Add(Warning);
	}

	// Check bone count
	if (Result.PerformanceStats.BoneCount > PerformanceLimits.BonesMax)
	{
		FUWAvatarValidationMessage Error;
		Error.bIsError = true;
		Error.Category = FName("Bones");
		Error.Title = NSLOCTEXT("AvatarUGC", "TooManyBones", "Too Many Bones");
		Error.Message = NSLOCTEXT("AvatarUGC", "TooManyBonesDesc", "Avatar exceeds maximum bone count.");
		Error.CurrentValue = FString::Printf(TEXT("%d"), Result.PerformanceStats.BoneCount);
		Error.LimitValue = FString::Printf(TEXT("%d"), PerformanceLimits.BonesMax);
		Result.Errors.Add(Error);
	}
	else if (Result.PerformanceStats.BoneRating >= EUWAvatarPerformanceRating::Poor)
	{
		FUWAvatarValidationMessage Warning;
		Warning.bIsError = false;
		Warning.Category = FName("Bones");
		Warning.Title = NSLOCTEXT("AvatarUGC", "HighBones", "High Bone Count");
		Warning.Message = NSLOCTEXT("AvatarUGC", "HighBonesDesc", "Avatar has many bones which may impact performance.");
		Warning.CurrentValue = FString::Printf(TEXT("%d"), Result.PerformanceStats.BoneCount);
		Warning.LimitValue = FString::Printf(TEXT("< %d for Good"), PerformanceLimits.BonesGood);
		Result.Warnings.Add(Warning);
	}

	// Check material count
	if (Result.PerformanceStats.MaterialCount > PerformanceLimits.MaterialsMax)
	{
		FUWAvatarValidationMessage Error;
		Error.bIsError = true;
		Error.Category = FName("Materials");
		Error.Title = NSLOCTEXT("AvatarUGC", "TooManyMats", "Too Many Materials");
		Error.Message = NSLOCTEXT("AvatarUGC", "TooManyMatsDesc", "Avatar exceeds maximum material count.");
		Error.CurrentValue = FString::Printf(TEXT("%d"), Result.PerformanceStats.MaterialCount);
		Error.LimitValue = FString::Printf(TEXT("%d"), PerformanceLimits.MaterialsMax);
		Result.Errors.Add(Error);
	}

	// Check texture memory
	if (Result.PerformanceStats.TextureMemoryMB > PerformanceLimits.TextureMemoryMax)
	{
		FUWAvatarValidationMessage Error;
		Error.bIsError = true;
		Error.Category = FName("Textures");
		Error.Title = NSLOCTEXT("AvatarUGC", "TooMuchVRAM", "Too Much Texture Memory");
		Error.Message = NSLOCTEXT("AvatarUGC", "TooMuchVRAMDesc", "Avatar textures exceed memory limit.");
		Error.CurrentValue = FString::Printf(TEXT("%.1f MB"), Result.PerformanceStats.TextureMemoryMB);
		Error.LimitValue = FString::Printf(TEXT("%d MB"), PerformanceLimits.TextureMemoryMax);
		Result.Errors.Add(Error);
	}

	// Determine final status
	if (Result.Errors.Num() > 0)
	{
		Result.Status = EUWAvatarValidationStatus::Invalid;
		Result.bCanUpload = false;
	}
	else if (Result.Warnings.Num() > 0)
	{
		Result.Status = EUWAvatarValidationStatus::Warning;
		Result.bCanUpload = true;
	}
	else
	{
		Result.Status = EUWAvatarValidationStatus::Valid;
		Result.bCanUpload = true;
	}

	OnAvatarValidationComplete.Broadcast(Result);
	return Result;
}

FUWAvatarValidationResult UUWAvatarUGCSubsystem::ValidateAvatarBlueprint(TSubclassOf<AActor> AvatarClass)
{
	FUWAvatarValidationResult Result;
	Result.Status = EUWAvatarValidationStatus::Validating;

	if (!AvatarClass)
	{
		FUWAvatarValidationMessage Error;
		Error.bIsError = true;
		Error.Category = FName("Blueprint");
		Error.Title = NSLOCTEXT("AvatarUGC", "NoBlueprint", "No Blueprint");
		Error.Message = NSLOCTEXT("AvatarUGC", "NoBlueprintDesc", "No avatar blueprint provided for validation.");
		Result.Errors.Add(Error);
		Result.Status = EUWAvatarValidationStatus::Error;
		Result.bCanUpload = false;
		return Result;
	}

	// Get default object to analyze
	AActor* DefaultActor = AvatarClass->GetDefaultObject<AActor>();
	if (!DefaultActor)
	{
		FUWAvatarValidationMessage Error;
		Error.bIsError = true;
		Error.Category = FName("Blueprint");
		Error.Title = NSLOCTEXT("AvatarUGC", "InvalidBlueprint", "Invalid Blueprint");
		Error.Message = NSLOCTEXT("AvatarUGC", "InvalidBlueprintDesc", "Could not analyze avatar blueprint.");
		Result.Errors.Add(Error);
		Result.Status = EUWAvatarValidationStatus::Error;
		Result.bCanUpload = false;
		return Result;
	}

	// Find skeletal mesh component
	TArray<USkeletalMeshComponent*> SkeletalMeshComponents;
	DefaultActor->GetComponents<USkeletalMeshComponent>(SkeletalMeshComponents);

	int32 TotalTriangles = 0;
	int32 TotalBones = 0;
	int32 TotalMaterials = 0;
	float TotalTextureMemory = 0.0f;

	for (USkeletalMeshComponent* SMC : SkeletalMeshComponents)
	{
		if (SMC && SMC->GetSkeletalMeshAsset())
		{
			FUWAvatarPerformanceStats Stats = CalculatePerformanceStats(SMC->GetSkeletalMeshAsset());
			TotalTriangles += Stats.TriangleCount;
			TotalBones += Stats.BoneCount;
			TotalMaterials += Stats.MaterialCount;
			TotalTextureMemory += Stats.TextureMemoryMB;
		}
	}

	Result.PerformanceStats.TriangleCount = TotalTriangles;
	Result.PerformanceStats.BoneCount = TotalBones;
	Result.PerformanceStats.MaterialCount = TotalMaterials;
	Result.PerformanceStats.TextureMemoryMB = TotalTextureMemory;
	Result.PerformanceStats.SkinnedMeshCount = SkeletalMeshComponents.Num();

	// Calculate ratings
	Result.PerformanceStats.TriangleRating = GetRatingForTriangles(TotalTriangles);
	Result.PerformanceStats.BoneRating = GetRatingForBones(TotalBones);
	Result.PerformanceStats.MaterialRating = GetRatingForMaterials(TotalMaterials);
	Result.PerformanceStats.TextureRating = GetRatingForTextures(TotalTextureMemory);

	// Overall rating is worst of all (highest enum value = worst)
	Result.PerformanceStats.OverallRating = static_cast<EUWAvatarPerformanceRating>(FMath::Max(
		FMath::Max(static_cast<uint8>(Result.PerformanceStats.TriangleRating), static_cast<uint8>(Result.PerformanceStats.BoneRating)),
		FMath::Max(static_cast<uint8>(Result.PerformanceStats.MaterialRating), static_cast<uint8>(Result.PerformanceStats.TextureRating))
	));

	// Run validation checks similar to mesh validation
	if (TotalTriangles > PerformanceLimits.TrianglesMax)
	{
		FUWAvatarValidationMessage Error;
		Error.bIsError = true;
		Error.Category = FName("Triangles");
		Error.Title = NSLOCTEXT("AvatarUGC", "TooManyTris", "Too Many Triangles");
		Error.Message = NSLOCTEXT("AvatarUGC", "TooManyTrisDesc", "Avatar exceeds maximum triangle count.");
		Error.CurrentValue = FString::Printf(TEXT("%d"), TotalTriangles);
		Error.LimitValue = FString::Printf(TEXT("%d"), PerformanceLimits.TrianglesMax);
		Result.Errors.Add(Error);
	}

	// Determine final status
	if (Result.Errors.Num() > 0)
	{
		Result.Status = EUWAvatarValidationStatus::Invalid;
		Result.bCanUpload = false;
	}
	else if (Result.Warnings.Num() > 0)
	{
		Result.Status = EUWAvatarValidationStatus::Warning;
		Result.bCanUpload = true;
	}
	else
	{
		Result.Status = EUWAvatarValidationStatus::Valid;
		Result.bCanUpload = true;
	}

	OnAvatarValidationComplete.Broadcast(Result);
	return Result;
}

EUWAvatarPerformanceRating UUWAvatarUGCSubsystem::GetRatingForTriangles(int32 Count) const
{
	if (Count <= PerformanceLimits.TrianglesExcellent) return EUWAvatarPerformanceRating::Excellent;
	if (Count <= PerformanceLimits.TrianglesGood) return EUWAvatarPerformanceRating::Good;
	if (Count <= PerformanceLimits.TrianglesMedium) return EUWAvatarPerformanceRating::Medium;
	if (Count <= PerformanceLimits.TrianglesPoor) return EUWAvatarPerformanceRating::Poor;
	return EUWAvatarPerformanceRating::VeryPoor;
}

EUWAvatarPerformanceRating UUWAvatarUGCSubsystem::GetRatingForBones(int32 Count) const
{
	if (Count <= PerformanceLimits.BonesExcellent) return EUWAvatarPerformanceRating::Excellent;
	if (Count <= PerformanceLimits.BonesGood) return EUWAvatarPerformanceRating::Good;
	if (Count <= PerformanceLimits.BonesMedium) return EUWAvatarPerformanceRating::Medium;
	if (Count <= PerformanceLimits.BonesPoor) return EUWAvatarPerformanceRating::Poor;
	return EUWAvatarPerformanceRating::VeryPoor;
}

EUWAvatarPerformanceRating UUWAvatarUGCSubsystem::GetRatingForMaterials(int32 Count) const
{
	if (Count <= PerformanceLimits.MaterialsExcellent) return EUWAvatarPerformanceRating::Excellent;
	if (Count <= PerformanceLimits.MaterialsGood) return EUWAvatarPerformanceRating::Good;
	if (Count <= PerformanceLimits.MaterialsMedium) return EUWAvatarPerformanceRating::Medium;
	if (Count <= PerformanceLimits.MaterialsPoor) return EUWAvatarPerformanceRating::Poor;
	return EUWAvatarPerformanceRating::VeryPoor;
}

EUWAvatarPerformanceRating UUWAvatarUGCSubsystem::GetRatingForTextures(float MemoryMB) const
{
	if (MemoryMB <= PerformanceLimits.TextureMemoryExcellent) return EUWAvatarPerformanceRating::Excellent;
	if (MemoryMB <= PerformanceLimits.TextureMemoryGood) return EUWAvatarPerformanceRating::Good;
	if (MemoryMB <= PerformanceLimits.TextureMemoryMedium) return EUWAvatarPerformanceRating::Medium;
	if (MemoryMB <= PerformanceLimits.TextureMemoryPoor) return EUWAvatarPerformanceRating::Poor;
	return EUWAvatarPerformanceRating::VeryPoor;
}

FText UUWAvatarUGCSubsystem::GetRatingDisplayName(EUWAvatarPerformanceRating Rating) const
{
	switch (Rating)
	{
	case EUWAvatarPerformanceRating::Excellent:
		return NSLOCTEXT("AvatarUGC", "RatingExcellent", "Excellent");
	case EUWAvatarPerformanceRating::Good:
		return NSLOCTEXT("AvatarUGC", "RatingGood", "Good");
	case EUWAvatarPerformanceRating::Medium:
		return NSLOCTEXT("AvatarUGC", "RatingMedium", "Medium");
	case EUWAvatarPerformanceRating::Poor:
		return NSLOCTEXT("AvatarUGC", "RatingPoor", "Poor");
	case EUWAvatarPerformanceRating::VeryPoor:
		return NSLOCTEXT("AvatarUGC", "RatingVeryPoor", "Very Poor");
	default:
		return FText::GetEmpty();
	}
}

FLinearColor UUWAvatarUGCSubsystem::GetRatingColor(EUWAvatarPerformanceRating Rating) const
{
	switch (Rating)
	{
	case EUWAvatarPerformanceRating::Excellent:
		return FLinearColor(0.0f, 1.0f, 0.4f);   // Bright green
	case EUWAvatarPerformanceRating::Good:
		return FLinearColor(0.5f, 1.0f, 0.0f);   // Yellow-green
	case EUWAvatarPerformanceRating::Medium:
		return FLinearColor(1.0f, 0.8f, 0.0f);   // Yellow
	case EUWAvatarPerformanceRating::Poor:
		return FLinearColor(1.0f, 0.4f, 0.0f);   // Orange
	case EUWAvatarPerformanceRating::VeryPoor:
		return FLinearColor(1.0f, 0.0f, 0.0f);   // Red
	default:
		return FLinearColor::White;
	}
}

bool UUWAvatarUGCSubsystem::BeginAvatarUpload(USkeletalMesh* Mesh, const FUWUGCAvatarMetadata& Metadata)
{
	if (!Mesh || IsUploadInProgress())
	{
		return false;
	}

	// Validate first
	FUWAvatarValidationResult ValidationResult = ValidateAvatarMesh(Mesh);
	if (!ValidationResult.bCanUpload)
	{
		OnAvatarUploadFailed.Broadcast(NSLOCTEXT("AvatarUGC", "ValidationFailed", "Avatar validation failed. Please fix errors and try again."));
		return false;
	}

	// Store for upload
	UploadingMesh = Mesh;
	CurrentUploadMetadata = Metadata;
	CurrentUploadMetadata.CreatorID = GetLocalPlayerID();
	CurrentUploadMetadata.PerformanceRating = ValidationResult.PerformanceStats.OverallRating;
	CurrentUploadMetadata.AvatarID = FGuid::NewGuid().ToString();

	// Update progress
	CurrentUploadProgress.Status = EUWAvatarUploadStatus::Preparing;
	CurrentUploadProgress.StatusMessage = NSLOCTEXT("AvatarUGC", "Preparing", "Preparing avatar for upload...");
	CurrentUploadProgress.ProgressPercent = 10.0f;
	OnAvatarUploadProgress.Broadcast(CurrentUploadProgress);

	// Create package
	FString PackagePath = FPaths::ProjectSavedDir() / TEXT("UWorlds/AvatarPackages") / CurrentUploadMetadata.AvatarID;
	IFileManager::Get().MakeDirectory(*PackagePath, true);

	CurrentUploadProgress.Status = EUWAvatarUploadStatus::Packaging;
	CurrentUploadProgress.StatusMessage = NSLOCTEXT("AvatarUGC", "Packaging", "Creating avatar package...");
	CurrentUploadProgress.ProgressPercent = 30.0f;
	OnAvatarUploadProgress.Broadcast(CurrentUploadProgress);

	if (!CreateAvatarPackage(Mesh, PackagePath))
	{
		CurrentUploadProgress.Status = EUWAvatarUploadStatus::Failed;
		OnAvatarUploadFailed.Broadcast(NSLOCTEXT("AvatarUGC", "PackageFailed", "Failed to create avatar package."));
		return false;
	}

	// Upload to server
	CurrentUploadProgress.Status = EUWAvatarUploadStatus::Uploading;
	CurrentUploadProgress.StatusMessage = NSLOCTEXT("AvatarUGC", "Uploading", "Uploading avatar...");
	CurrentUploadProgress.ProgressPercent = 50.0f;
	OnAvatarUploadProgress.Broadcast(CurrentUploadProgress);

	UploadPackageToServer(PackagePath, CurrentUploadMetadata);

	return true;
}

bool UUWAvatarUGCSubsystem::BeginAvatarBlueprintUpload(TSubclassOf<AActor> AvatarClass, const FUWUGCAvatarMetadata& Metadata)
{
	if (!AvatarClass || IsUploadInProgress())
	{
		return false;
	}

	// Validate first
	FUWAvatarValidationResult ValidationResult = ValidateAvatarBlueprint(AvatarClass);
	if (!ValidationResult.bCanUpload)
	{
		OnAvatarUploadFailed.Broadcast(NSLOCTEXT("AvatarUGC", "ValidationFailed", "Avatar validation failed. Please fix errors and try again."));
		return false;
	}

	CurrentUploadProgress.Status = EUWAvatarUploadStatus::Preparing;
	CurrentUploadProgress.StatusMessage = NSLOCTEXT("AvatarUGC", "PreparingBP", "Preparing avatar blueprint...");
	OnAvatarUploadProgress.Broadcast(CurrentUploadProgress);

	const FString ServiceUrl = CVarAvatarServiceUrl.GetValueOnGameThread();
	if (ServiceUrl.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWAvatarUGCSubsystem::BeginAvatarBlueprintUpload - uw.AvatarServiceUrl is not configured. "
			"Simulating upload success for development. Set the CVar to enable real uploads."));
		OnUploadCompleted(true, FGuid::NewGuid().ToString(), FText::GetEmpty());
	}
	else
	{
		// Package the blueprint metadata and POST to the avatar service
		TSharedPtr<FJsonObject> PayloadJson = MakeShareable(new FJsonObject);
		PayloadJson->SetStringField(TEXT("class_name"), AvatarClass->GetName());
		PayloadJson->SetStringField(TEXT("class_path"), AvatarClass->GetPathName());

		FString PayloadStr;
		TSharedRef<TJsonWriter<>> JsonWriter = TJsonWriterFactory<>::Create(&PayloadStr);
		FJsonSerializer::Serialize(PayloadJson.ToSharedRef(), JsonWriter);

		TSharedRef<IHttpRequest> Request = FHttpModule::Get().CreateRequest();
		Request->SetVerb(TEXT("POST"));
		Request->SetURL(ServiceUrl / TEXT("api/v1/avatars/blueprints"));
		Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
		Request->SetContentAsString(PayloadStr);

		Request->OnProcessRequestComplete().BindLambda(
			[this](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bConnSuccess)
			{
				if (!bConnSuccess || !Resp.IsValid())
				{
					UE_LOG(LogTemp, Error, TEXT("UWAvatarUGCSubsystem: Blueprint upload request failed (no response)"));
					OnUploadCompleted(false, TEXT(""), NSLOCTEXT("AvatarUGC", "UploadNoResponse", "Upload failed: no response from server."));
					return;
				}

				const int32 Code = Resp->GetResponseCode();
				if (Code >= 200 && Code < 300)
				{
					// Parse avatar ID from response
					TSharedPtr<FJsonObject> RespJson;
					TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());
					FString AvatarID;
					if (FJsonSerializer::Deserialize(Reader, RespJson) && RespJson.IsValid())
					{
						RespJson->TryGetStringField(TEXT("avatar_id"), AvatarID);
					}
					if (AvatarID.IsEmpty())
					{
						AvatarID = FGuid::NewGuid().ToString();
					}
					OnUploadCompleted(true, AvatarID, FText::GetEmpty());
				}
				else
				{
					UE_LOG(LogTemp, Error, TEXT("UWAvatarUGCSubsystem: Blueprint upload failed HTTP %d — %s"),
						Code, *Resp->GetContentAsString());
					OnUploadCompleted(false, TEXT(""),
						FText::Format(NSLOCTEXT("AvatarUGC", "UploadHTTPError", "Upload failed: HTTP {0}"), FText::AsNumber(Code)));
				}
			});

		Request->ProcessRequest();
	}

	return true;
}

void UUWAvatarUGCSubsystem::CancelUpload()
{
	if (IsUploadInProgress())
	{
		CurrentUploadProgress.Status = EUWAvatarUploadStatus::None;
		UploadingMesh = nullptr;
	}
}

bool UUWAvatarUGCSubsystem::IsUploadInProgress() const
{
	return CurrentUploadProgress.Status != EUWAvatarUploadStatus::None &&
		   CurrentUploadProgress.Status != EUWAvatarUploadStatus::Complete &&
		   CurrentUploadProgress.Status != EUWAvatarUploadStatus::Failed;
}

TArray<FUWUGCAvatarMetadata> UUWAvatarUGCSubsystem::GetMyUploadedAvatars() const
{
	return MyUploadedAvatars;
}

TArray<FUWUGCAvatarMetadata> UUWAvatarUGCSubsystem::GetMyFavoritedAvatars() const
{
	TArray<FUWUGCAvatarMetadata> Result;

	for (const FString& AvatarID : FavoritedAvatarIDs)
	{
		if (const FUWUGCAvatarMetadata* Metadata = AvatarMetadataCache.Find(AvatarID))
		{
			Result.Add(*Metadata);
		}
	}

	return Result;
}

bool UUWAvatarUGCSubsystem::UpdateAvatarMetadata(const FString& AvatarID, const FUWUGCAvatarMetadata& Metadata)
{
	// Find in my uploaded avatars
	for (FUWUGCAvatarMetadata& Avatar : MyUploadedAvatars)
	{
		if (Avatar.AvatarID == AvatarID)
		{
			// Only update allowed fields
			Avatar.Name = Metadata.Name;
			Avatar.Description = Metadata.Description;
			Avatar.Visibility = Metadata.Visibility;
			Avatar.Tags = Metadata.Tags;
			Avatar.bIsAgeRestricted = Metadata.bIsAgeRestricted;
			Avatar.UpdatedAt = FDateTime::Now();

			SaveData();
			return true;
		}
	}

	return false;
}

bool UUWAvatarUGCSubsystem::DeleteUploadedAvatar(const FString& AvatarID)
{
	for (int32 i = MyUploadedAvatars.Num() - 1; i >= 0; --i)
	{
		if (MyUploadedAvatars[i].AvatarID == AvatarID)
		{
			MyUploadedAvatars.RemoveAt(i);
			SaveData();
			return true;
		}
	}

	return false;
}

bool UUWAvatarUGCSubsystem::SetAvatarVisibility(const FString& AvatarID, EUWAvatarVisibility Visibility)
{
	for (FUWUGCAvatarMetadata& Avatar : MyUploadedAvatars)
	{
		if (Avatar.AvatarID == AvatarID)
		{
			Avatar.Visibility = Visibility;
			Avatar.UpdatedAt = FDateTime::Now();
			SaveData();
			return true;
		}
	}

	return false;
}

void UUWAvatarUGCSubsystem::SearchAvatars(const FUWAvatarSearchFilters& Filters)
{
	// In production, this would make an API call
	// For now, return cached/demo data
	FUWAvatarSearchResults Results;

	for (const auto& Pair : AvatarMetadataCache)
	{
		const FUWUGCAvatarMetadata& Avatar = Pair.Value;

		// Apply filters
		if (Avatar.Visibility != EUWAvatarVisibility::Public)
		{
			continue;
		}

		if (!Filters.SearchQuery.IsEmpty() &&
			!Avatar.Name.Contains(Filters.SearchQuery, ESearchCase::IgnoreCase))
		{
			continue;
		}

		if (Avatar.PerformanceRating > Filters.MinPerformanceRating)
		{
			continue;
		}

		if (!Filters.bIncludeAgeRestricted && Avatar.bIsAgeRestricted)
		{
			continue;
		}

		if (Filters.bFeaturedOnly && !Avatar.bIsFeatured)
		{
			continue;
		}

		Results.Avatars.Add(Avatar);
	}

	Results.TotalResults = Results.Avatars.Num();
	Results.bHasMore = false;

	OnAvatarSearchComplete.Broadcast(Results);
}

void UUWAvatarUGCSubsystem::GetFeaturedAvatars()
{
	FUWAvatarSearchFilters Filters;
	Filters.bFeaturedOnly = true;
	SearchAvatars(Filters);
}

void UUWAvatarUGCSubsystem::GetPopularAvatars(int32 Count)
{
	FUWAvatarSearchFilters Filters;
	Filters.SortBy = FName("Popular");
	Filters.PageSize = Count;
	SearchAvatars(Filters);
}

void UUWAvatarUGCSubsystem::GetRecentAvatars(int32 Count)
{
	FUWAvatarSearchFilters Filters;
	Filters.SortBy = FName("Recent");
	Filters.PageSize = Count;
	SearchAvatars(Filters);
}

bool UUWAvatarUGCSubsystem::GetAvatarMetadata(const FString& AvatarID, FUWUGCAvatarMetadata& OutMetadata) const
{
	if (const FUWUGCAvatarMetadata* Metadata = AvatarMetadataCache.Find(AvatarID))
	{
		OutMetadata = *Metadata;
		return true;
	}

	// Check my uploads
	for (const FUWUGCAvatarMetadata& Avatar : MyUploadedAvatars)
	{
		if (Avatar.AvatarID == AvatarID)
		{
			OutMetadata = Avatar;
			return true;
		}
	}

	return false;
}

bool UUWAvatarUGCSubsystem::DownloadAvatar(const FString& AvatarID)
{
	if (IsAvatarDownloaded(AvatarID))
	{
		OnAvatarDownloadComplete.Broadcast(AvatarID);
		return true;
	}

	// In production, would download from server
	// For now, just mark as complete
	OnAvatarDownloadComplete.Broadcast(AvatarID);
	return true;
}

bool UUWAvatarUGCSubsystem::IsAvatarDownloaded(const FString& AvatarID) const
{
	return DownloadedMeshes.Contains(AvatarID);
}

USkeletalMesh* UUWAvatarUGCSubsystem::GetDownloadedAvatarMesh(const FString& AvatarID)
{
	if (USkeletalMesh** Mesh = DownloadedMeshes.Find(AvatarID))
	{
		return *Mesh;
	}
	return nullptr;
}

void UUWAvatarUGCSubsystem::ClearDownloadCache()
{
	DownloadedMeshes.Empty();
}

float UUWAvatarUGCSubsystem::GetCacheSizeMB() const
{
	// In production, would calculate actual cache size
	return 0.0f;
}

bool UUWAvatarUGCSubsystem::AddToFavorites(const FString& AvatarID)
{
	if (!FavoritedAvatarIDs.Contains(AvatarID))
	{
		FavoritedAvatarIDs.Add(AvatarID);
		SaveData();
		return true;
	}
	return false;
}

bool UUWAvatarUGCSubsystem::RemoveFromFavorites(const FString& AvatarID)
{
	if (FavoritedAvatarIDs.Remove(AvatarID) > 0)
	{
		SaveData();
		return true;
	}
	return false;
}

bool UUWAvatarUGCSubsystem::IsAvatarFavorited(const FString& AvatarID) const
{
	return FavoritedAvatarIDs.Contains(AvatarID);
}

bool UUWAvatarUGCSubsystem::ReportAvatar(const FString& AvatarID, const FString& Reason)
{
	// In production, would send to moderation system
	UE_LOG(LogTemp, Log, TEXT("Avatar reported: %s - Reason: %s"), *AvatarID, *Reason);
	return true;
}

FUWAvatarPerformanceStats UUWAvatarUGCSubsystem::CalculatePerformanceStats(USkeletalMesh* Mesh)
{
	FUWAvatarPerformanceStats Stats;

	if (!Mesh)
	{
		return Stats;
	}

	// Get render data
	if (FSkeletalMeshRenderData* RenderData = Mesh->GetResourceForRendering())
	{
		// Count triangles across all LODs (use LOD0)
		if (RenderData->LODRenderData.Num() > 0)
		{
			const FSkeletalMeshLODRenderData& LOD0 = RenderData->LODRenderData[0];

			for (const FSkelMeshRenderSection& Section : LOD0.RenderSections)
			{
				Stats.TriangleCount += Section.NumTriangles;
			}

			Stats.MaterialCount = LOD0.RenderSections.Num();
		}
	}

	// Get bone count
	if (const USkeleton* Skeleton = Mesh->GetSkeleton())
	{
		Stats.BoneCount = Skeleton->GetReferenceSkeleton().GetNum();
	}

	// Calculate texture memory
	Stats.TextureMemoryMB = CalculateTextureMemory(Mesh);

	// Calculate ratings
	Stats.TriangleRating = GetRatingForTriangles(Stats.TriangleCount);
	Stats.BoneRating = GetRatingForBones(Stats.BoneCount);
	Stats.MaterialRating = GetRatingForMaterials(Stats.MaterialCount);
	Stats.TextureRating = GetRatingForTextures(Stats.TextureMemoryMB);

	// Overall is worst rating
	Stats.OverallRating = static_cast<EUWAvatarPerformanceRating>(FMath::Max(
		FMath::Max(static_cast<uint8>(Stats.TriangleRating), static_cast<uint8>(Stats.BoneRating)),
		FMath::Max(static_cast<uint8>(Stats.MaterialRating), static_cast<uint8>(Stats.TextureRating))
	));

	return Stats;
}

float UUWAvatarUGCSubsystem::CalculateTextureMemory(USkeletalMesh* Mesh)
{
	float TotalMemory = 0.0f;

	if (!Mesh)
	{
		return TotalMemory;
	}

	// Get materials and their textures
	for (const FSkeletalMaterial& Material : Mesh->GetMaterials())
	{
		if (UMaterialInterface* Mat = Material.MaterialInterface)
		{
			// Get textures used by material
			TArray<UTexture*> Textures;
			Mat->GetUsedTextures(Textures, EMaterialQualityLevel::High, true, ERHIFeatureLevel::SM5, true);

			for (UTexture* Texture : Textures)
			{
				if (UTexture2D* Tex2D = Cast<UTexture2D>(Texture))
				{
					// Estimate memory (width * height * bytes per pixel * mip factor)
					int32 Width = Tex2D->GetSizeX();
					int32 Height = Tex2D->GetSizeY();
					int32 BytesPerPixel = 4; // Assume RGBA

					float MipFactor = 1.33f; // Approximate for full mip chain
					float TextureMemory = (Width * Height * BytesPerPixel * MipFactor) / (1024.0f * 1024.0f);
					TotalMemory += TextureMemory;
				}
			}
		}
	}

	return TotalMemory;
}

bool UUWAvatarUGCSubsystem::ValidateSkeleton(USkeletalMesh* Mesh, TArray<FUWAvatarValidationMessage>& OutMessages)
{
	if (!Mesh || !Mesh->GetSkeleton())
	{
		FUWAvatarValidationMessage Error;
		Error.bIsError = true;
		Error.Category = FName("Skeleton");
		Error.Title = NSLOCTEXT("AvatarUGC", "NoSkeleton", "No Skeleton");
		Error.Message = NSLOCTEXT("AvatarUGC", "NoSkeletonDesc", "Mesh has no valid skeleton.");
		OutMessages.Add(Error);
		return false;
	}

	const FReferenceSkeleton& RefSkeleton = Mesh->GetSkeleton()->GetReferenceSkeleton();

	// Check for required bones (humanoid avatar)
	TArray<FName> RequiredBones = {
		FName("root"),
		FName("pelvis"),
		FName("spine_01"),
		FName("head")
	};

	for (const FName& BoneName : RequiredBones)
	{
		int32 BoneIndex = RefSkeleton.FindBoneIndex(BoneName);
		if (BoneIndex == INDEX_NONE)
		{
			// Try alternative names
			// For now just warn, don't error
			FUWAvatarValidationMessage Warning;
			Warning.bIsError = false;
			Warning.Category = FName("Skeleton");
			Warning.Title = NSLOCTEXT("AvatarUGC", "MissingBone", "Missing Bone");
			Warning.Message = FText::Format(
				NSLOCTEXT("AvatarUGC", "MissingBoneDesc", "Missing expected bone: {0}. Avatar may not animate correctly."),
				FText::FromName(BoneName));
			OutMessages.Add(Warning);
		}
	}

	return true;
}

bool UUWAvatarUGCSubsystem::CreateAvatarPackage(USkeletalMesh* Mesh, const FString& PackagePath)
{
	// In production, this would:
	// 1. Export mesh to a portable format
	// 2. Package textures and materials
	// 3. Create metadata file
	// 4. Compress into a single archive

	// For now, just create metadata
	TSharedPtr<FJsonObject> MetadataJson = MakeShareable(new FJsonObject);
	MetadataJson->SetStringField(TEXT("AvatarID"), CurrentUploadMetadata.AvatarID);
	MetadataJson->SetStringField(TEXT("Name"), CurrentUploadMetadata.Name);
	MetadataJson->SetStringField(TEXT("Description"), CurrentUploadMetadata.Description);
	MetadataJson->SetNumberField(TEXT("PerformanceRating"), (int32)CurrentUploadMetadata.PerformanceRating);

	FString MetadataString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&MetadataString);
	FJsonSerializer::Serialize(MetadataJson.ToSharedRef(), Writer);

	FString MetadataPath = PackagePath / TEXT("metadata.json");
	return FFileHelper::SaveStringToFile(MetadataString, *MetadataPath);
}

UTexture2D* UUWAvatarUGCSubsystem::GenerateThumbnail(USkeletalMesh* Mesh)
{
	// In production, would render the mesh to a texture
	// For now, return nullptr (no thumbnail)
	return nullptr;
}

void UUWAvatarUGCSubsystem::UploadPackageToServer(const FString& PackagePath, const FUWUGCAvatarMetadata& Metadata)
{
	CurrentUploadProgress.ProgressPercent = 80.0f;
	CurrentUploadProgress.StatusMessage = NSLOCTEXT("AvatarUGC", "Uploading", "Uploading to server...");
	CurrentUploadProgress.Status = EUWAvatarUploadStatus::Processing;
	OnAvatarUploadProgress.Broadcast(CurrentUploadProgress);

	const FString ServiceUrl = CVarAvatarServiceUrl.GetValueOnGameThread();
	if (ServiceUrl.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("UWAvatarUGCSubsystem::UploadPackageToServer - uw.AvatarServiceUrl is not configured. "
			"Simulating upload success for development. Set the CVar to enable real uploads."));
		OnUploadCompleted(true, Metadata.AvatarID, FText::GetEmpty());
		return;
	}

	// Read the metadata.json from the package
	FString MetadataPath = PackagePath / TEXT("metadata.json");
	FString MetadataStr;
	if (!FFileHelper::LoadFileToString(MetadataStr, *MetadataPath))
	{
		UE_LOG(LogTemp, Error, TEXT("UWAvatarUGCSubsystem: Failed to read metadata from %s"), *MetadataPath);
		OnUploadCompleted(false, TEXT(""),
			NSLOCTEXT("AvatarUGC", "MetadataReadFail", "Failed to read avatar package metadata."));
		return;
	}

	// POST the metadata to the avatar service
	TSharedRef<IHttpRequest> Request = FHttpModule::Get().CreateRequest();
	Request->SetVerb(TEXT("POST"));
	Request->SetURL(ServiceUrl / TEXT("api/v1/avatars/packages"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(MetadataStr);

	// Capture Metadata.AvatarID for the callback
	const FString AvatarID = Metadata.AvatarID;

	Request->OnProcessRequestComplete().BindLambda(
		[this, AvatarID](FHttpRequestPtr Req, FHttpResponsePtr Resp, bool bConnSuccess)
		{
			if (!bConnSuccess || !Resp.IsValid())
			{
				UE_LOG(LogTemp, Error, TEXT("UWAvatarUGCSubsystem: Package upload request failed (no response)"));
				OnUploadCompleted(false, TEXT(""),
					NSLOCTEXT("AvatarUGC", "PkgUploadNoResponse", "Package upload failed: no response from server."));
				return;
			}

			const int32 Code = Resp->GetResponseCode();
			if (Code >= 200 && Code < 300)
			{
				// Try to get server-assigned avatar ID, fall back to local
				FString ServerAvatarID;
				TSharedPtr<FJsonObject> RespJson;
				TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Resp->GetContentAsString());
				if (FJsonSerializer::Deserialize(Reader, RespJson) && RespJson.IsValid())
				{
					RespJson->TryGetStringField(TEXT("avatar_id"), ServerAvatarID);
				}
				OnUploadCompleted(true, ServerAvatarID.IsEmpty() ? AvatarID : ServerAvatarID, FText::GetEmpty());
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("UWAvatarUGCSubsystem: Package upload failed HTTP %d — %s"),
					Code, *Resp->GetContentAsString());
				OnUploadCompleted(false, TEXT(""),
					FText::Format(NSLOCTEXT("AvatarUGC", "PkgUploadHTTPError", "Package upload failed: HTTP {0}"), FText::AsNumber(Code)));
			}
		});

	Request->ProcessRequest();
}

void UUWAvatarUGCSubsystem::OnUploadCompleted(bool bSuccess, const FString& AvatarID, const FText& ErrorMessage)
{
	if (bSuccess)
	{
		CurrentUploadProgress.Status = EUWAvatarUploadStatus::Complete;
		CurrentUploadProgress.ProgressPercent = 100.0f;
		CurrentUploadProgress.ResultAvatarID = AvatarID;
		CurrentUploadProgress.StatusMessage = NSLOCTEXT("AvatarUGC", "UploadComplete", "Upload complete!");

		// Add to my uploads
		CurrentUploadMetadata.AvatarID = AvatarID;
		MyUploadedAvatars.Add(CurrentUploadMetadata);

		SaveData();

		OnAvatarUploadProgress.Broadcast(CurrentUploadProgress);
		OnAvatarUploadComplete.Broadcast(AvatarID);
	}
	else
	{
		CurrentUploadProgress.Status = EUWAvatarUploadStatus::Failed;
		CurrentUploadProgress.ErrorMessage = ErrorMessage;

		OnAvatarUploadProgress.Broadcast(CurrentUploadProgress);
		OnAvatarUploadFailed.Broadcast(ErrorMessage);
	}

	UploadingMesh = nullptr;
}

void UUWAvatarUGCSubsystem::LoadData()
{
	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("UWorlds");
	FString FilePath = SaveDir / TEXT("AvatarUGCData.json");

	FString JsonString;
	if (FFileHelper::LoadFileToString(JsonString, *FilePath))
	{
		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);

		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			// Load favorited avatars
			if (JsonObject->HasField(TEXT("Favorites")))
			{
				TArray<TSharedPtr<FJsonValue>> FavArray = JsonObject->GetArrayField(TEXT("Favorites"));
				for (const TSharedPtr<FJsonValue>& Value : FavArray)
				{
					FavoritedAvatarIDs.Add(Value->AsString());
				}
			}

			UE_LOG(LogTemp, Log, TEXT("UWAvatarUGCSubsystem: Loaded UGC data"));
		}
	}
}

void UUWAvatarUGCSubsystem::SaveData()
{
	FString SaveDir = FPaths::ProjectSavedDir() / TEXT("UWorlds");
	IFileManager::Get().MakeDirectory(*SaveDir, true);

	TSharedPtr<FJsonObject> JsonObject = MakeShareable(new FJsonObject);

	// Save favorites
	TArray<TSharedPtr<FJsonValue>> FavArray;
	for (const FString& AvatarID : FavoritedAvatarIDs)
	{
		FavArray.Add(MakeShareable(new FJsonValueString(AvatarID)));
	}
	JsonObject->SetArrayField(TEXT("Favorites"), FavArray);

	// Save my uploads (basic info)
	TArray<TSharedPtr<FJsonValue>> UploadsArray;
	for (const FUWUGCAvatarMetadata& Avatar : MyUploadedAvatars)
	{
		TSharedPtr<FJsonObject> AvatarObj = MakeShareable(new FJsonObject);
		AvatarObj->SetStringField(TEXT("AvatarID"), Avatar.AvatarID);
		AvatarObj->SetStringField(TEXT("Name"), Avatar.Name);
		AvatarObj->SetNumberField(TEXT("Visibility"), (int32)Avatar.Visibility);
		AvatarObj->SetNumberField(TEXT("PerformanceRating"), (int32)Avatar.PerformanceRating);
		UploadsArray.Add(MakeShareable(new FJsonValueObject(AvatarObj)));
	}
	JsonObject->SetArrayField(TEXT("MyUploads"), UploadsArray);

	// Serialize and save
	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);

	FString FilePath = SaveDir / TEXT("AvatarUGCData.json");
	FFileHelper::SaveStringToFile(OutputString, *FilePath);
}

FString UUWAvatarUGCSubsystem::GetLocalPlayerID() const
{
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UWorld* World = GI->GetWorld())
		{
			if (const ULocalPlayer* LP = World->GetFirstLocalPlayerFromController())
			{
				FUniqueNetIdRepl NetId = LP->GetPreferredUniqueNetId();
				if (NetId.IsValid())
				{
					return NetId->ToString();
				}
			}
			// Fallback: use player controller's PlayerState
			if (APlayerController* PC = World->GetFirstPlayerController())
			{
				if (APlayerState* PS = PC->GetPlayerState<APlayerState>())
				{
					return FString::FromInt(PS->GetPlayerId());
				}
			}
		}
	}
	return TEXT("local_player");
}
