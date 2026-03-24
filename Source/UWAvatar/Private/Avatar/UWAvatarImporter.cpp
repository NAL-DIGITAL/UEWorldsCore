// Copyright NALWorlds Team. All Rights Reserved.

#include "Avatar/UWAvatarImporter.h"
#include "Avatar/UWAvatarTags.h"
#include "UWAvatar.h"
#include "Misc/SecureHash.h"
#include "Misc/FileHelper.h"
#include "JsonObjectConverter.h"
#include "HAL/PlatformFilemanager.h"
#include "Materials/MaterialInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/MorphTarget.h"

#if PLATFORM_WINDOWS || PLATFORM_MAC || PLATFORM_ANDROID
#include "LoaderBPFunctionLibrary.h"
#include "VrmAssetListObject.h"
#endif

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

FString UUWAvatarImporter::ComputeFileHash(const FString& FilePath)
{
	TArray<uint8> FileData;
	if (!FFileHelper::LoadFileToArray(FileData, *FilePath))
	{
		return FString();
	}

	FSHA1 Sha1;
	Sha1.Update(FileData.GetData(), FileData.Num());
	Sha1.Final();

	uint8 Digest[FSHA1::DigestSize];
	Sha1.GetHash(Digest);

	return BytesToHex(Digest, FSHA1::DigestSize);
}

FString UUWAvatarImporter::GetCacheDir(const FString& Hash)
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AvatarCache"), Hash);
}

// ---------------------------------------------------------------------------
// Import entry point
// ---------------------------------------------------------------------------

void UUWAvatarImporter::ImportVRMFile(const FString& FilePath)
{
	CurrentFilePath = FilePath;
	OnImportProgress.Broadcast(0.0f);

	// Compute hash for cache lookup
	CurrentHash = ComputeFileHash(FilePath);
	if (CurrentHash.IsEmpty())
	{
		OnImportComplete.Broadcast(false, FString::Printf(TEXT("Failed to read file: %s"), *FilePath));
		return;
	}

	OnImportProgress.Broadcast(0.1f);

	// Check cache first
	if (LoadFromCache(CurrentHash))
	{
		UE_LOG(LogUWAvatar, Log, TEXT("Loaded avatar from cache: %s"), *CurrentHash);
		OnImportProgress.Broadcast(1.0f);
		OnImportComplete.Broadcast(true, FString());
		return;
	}

	OnImportProgress.Broadcast(0.2f);

	// Platform-guarded VRM loading
#if PLATFORM_WINDOWS || PLATFORM_MAC || PLATFORM_ANDROID
	FImportOptionData Options;
	Options.init();

	UVrmAssetListObject* ResultAsset = nullptr;
	const bool bLoadSuccess = ULoaderBPFunctionLibrary::LoadVRMFile(nullptr, ResultAsset, FilePath, Options);

	if (!bLoadSuccess || !ResultAsset || !ResultAsset->SkeletalMesh)
	{
		OnImportComplete.Broadcast(false, FString::Printf(TEXT("VRM4U failed to load: %s"), *FilePath));
		return;
	}

	VrmAssetList = ResultAsset;
	ImportedMesh = ResultAsset->SkeletalMesh;

	OnImportProgress.Broadcast(0.5f);

	// Extract metadata from the loaded VRM
	ExtractMetadata();

	OnImportProgress.Broadcast(0.7f);

	// Setup IK retargeting for ALS compatibility
	SetupRetargeting();

	OnImportProgress.Broadcast(0.9f);

	// Persist to disk cache
	SaveToCache();

	OnImportProgress.Broadcast(1.0f);
	UE_LOG(LogUWAvatar, Log, TEXT("VRM import complete: %s (hash: %s)"), *FilePath, *CurrentHash);
	OnImportComplete.Broadcast(true, FString());

#else
	OnImportComplete.Broadcast(false, TEXT("VRM import not available on this platform"));
#endif
}

// ---------------------------------------------------------------------------
// Metadata extraction
// ---------------------------------------------------------------------------

namespace UWAvatarImporterPrivate
{
	/** Map a material slot name to an avatar slot tag via name heuristics. */
	FGameplayTag ClassifyMaterialSlot(const FString& SlotName)
	{
		const FString Lower = SlotName.ToLower();

		if (Lower.Contains(TEXT("skin")) || Lower.Contains(TEXT("body")) || Lower.Contains(TEXT("face")))
		{
			return UWTags::Avatar_Slot_Skin.GetTag();
		}
		if (Lower.Contains(TEXT("hair")))
		{
			return UWTags::Avatar_Slot_Hair.GetTag();
		}
		if (Lower.Contains(TEXT("eye")))
		{
			return UWTags::Avatar_Slot_Eyes.GetTag();
		}
		if (Lower.Contains(TEXT("top")) || Lower.Contains(TEXT("shirt")) || Lower.Contains(TEXT("jacket"))
			|| Lower.Contains(TEXT("coat")) || Lower.Contains(TEXT("upper")))
		{
			return UWTags::Avatar_Slot_Top.GetTag();
		}
		if (Lower.Contains(TEXT("bottom")) || Lower.Contains(TEXT("pants")) || Lower.Contains(TEXT("skirt"))
			|| Lower.Contains(TEXT("lower")) || Lower.Contains(TEXT("leg")))
		{
			return UWTags::Avatar_Slot_Bottom.GetTag();
		}
		if (Lower.Contains(TEXT("shoe")) || Lower.Contains(TEXT("foot")) || Lower.Contains(TEXT("boot")))
		{
			return UWTags::Avatar_Slot_Shoes.GetTag();
		}

		// Fallback: accessories or unknown slots map to Accessory
		return UWTags::Avatar_Slot_Accessory.GetTag();
	}
}

void UUWAvatarImporter::ExtractMetadata()
{
	if (!ImportedMesh)
	{
		return;
	}

	Metadata = FUWAvatarImportMetadata();
	Metadata.SourceHash = CurrentHash;

	// --- Material slot mapping ---
	const TArray<FSkeletalMaterial>& Materials = ImportedMesh->GetMaterials();
	for (int32 MatIdx = 0; MatIdx < Materials.Num(); ++MatIdx)
	{
		const FSkeletalMaterial& MatSlot = Materials[MatIdx];
		const FString SlotName = MatSlot.MaterialSlotName.ToString();
		const FGameplayTag SlotTag = UWAvatarImporterPrivate::ClassifyMaterialSlot(SlotName);

		Metadata.SlotToMaterialIndex.Add(SlotTag, MatIdx);

		// Extract default MToon color parameters from the material instance
		FUWAvatarMaterialOverride DefaultOverride;
		DefaultOverride.SlotTag = SlotTag;

		UMaterialInstance* MatInstance = Cast<UMaterialInstance>(MatSlot.MaterialInterface);
		if (MatInstance)
		{
			for (const FVectorParameterValue& VecParam : MatInstance->VectorParameterValues)
			{
				const FString ParamName = VecParam.ParameterInfo.Name.ToString();

				if (ParamName.Contains(TEXT("mtoon_Color")) || ParamName.Contains(TEXT("_MainColor"))
					|| ParamName.Contains(TEXT("_Color")))
				{
					DefaultOverride.BaseColor = VecParam.ParameterValue;
				}
				else if (ParamName.Contains(TEXT("mtoon_ShadeColor")) || ParamName.Contains(TEXT("_ShadeColor")))
				{
					DefaultOverride.ShadeColor = VecParam.ParameterValue;
				}
				else if (ParamName.Contains(TEXT("mtoon_RimColor")) || ParamName.Contains(TEXT("_RimColor")))
				{
					DefaultOverride.RimColor = VecParam.ParameterValue;
				}
				else if (ParamName.Contains(TEXT("mtoon_OutlineColor")) || ParamName.Contains(TEXT("_OutlineColor")))
				{
					DefaultOverride.OutlineColor = VecParam.ParameterValue;
				}
			}

			for (const FScalarParameterValue& ScalarParam : MatInstance->ScalarParameterValues)
			{
				const FString ParamName = ScalarParam.ParameterInfo.Name.ToString();
				if (ParamName.Contains(TEXT("mtoon_OutlineWidth")) || ParamName.Contains(TEXT("_OutlineWidth")))
				{
					DefaultOverride.OutlineWidth = ScalarParam.ParameterValue;
				}
			}
		}

		Metadata.DefaultColors.Add(MoveTemp(DefaultOverride));
	}

	// --- Morph targets ---
	const TArray<TObjectPtr<UMorphTarget>>& MorphTargets = ImportedMesh->GetMorphTargets();
	Metadata.MorphTargetNames.Reserve(MorphTargets.Num());
	for (const TObjectPtr<UMorphTarget>& Morph : MorphTargets)
	{
		if (Morph)
		{
			Metadata.MorphTargetNames.Add(Morph->GetFName());
		}
	}

	UE_LOG(LogUWAvatar, Log, TEXT("Extracted metadata: %d material slots, %d morph targets"),
		Metadata.SlotToMaterialIndex.Num(), Metadata.MorphTargetNames.Num());
}

// ---------------------------------------------------------------------------
// IK Retargeting setup
// ---------------------------------------------------------------------------

void UUWAvatarImporter::SetupRetargeting()
{
#if PLATFORM_WINDOWS || PLATFORM_MAC || PLATFORM_ANDROID
	if (!ImportedMesh)
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("SetupRetargeting: No imported mesh available"));
		return;
	}

	UObject* OutRigIK = nullptr;
	UObject* OutRetargeter = nullptr;

	ULoaderBPFunctionLibrary::VRMGenerateEpicSkeletonToHumanoidIKRig(
		ImportedMesh, OutRigIK, OutRetargeter, nullptr);

	if (OutRetargeter)
	{
		CachedRetargeter = OutRetargeter;
		UE_LOG(LogUWAvatar, Log, TEXT("IK retargeter created successfully"));
	}
	else
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("VRMGenerateEpicSkeletonToHumanoidIKRig did not produce a retargeter"));
	}
#else
	UE_LOG(LogUWAvatar, Warning, TEXT("IK retargeting setup not available on this platform"));
#endif
}

// ---------------------------------------------------------------------------
// Cache management
// ---------------------------------------------------------------------------

void UUWAvatarImporter::SaveToCache()
{
	if (CurrentHash.IsEmpty())
	{
		return;
	}

	const FString CacheDir = GetCacheDir(CurrentHash);
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();
	PlatformFile.CreateDirectoryTree(*CacheDir);

	// Serialize metadata to JSON
	FString JsonString;
	if (FJsonObjectConverter::UStructToJsonObjectString(Metadata, JsonString))
	{
		const FString MetadataPath = FPaths::Combine(CacheDir, TEXT("metadata.json"));
		FFileHelper::SaveStringToFile(JsonString, *MetadataPath);
		UE_LOG(LogUWAvatar, Log, TEXT("Saved avatar cache: %s"), *MetadataPath);
	}
	else
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("Failed to serialize avatar metadata to JSON"));
	}
}

bool UUWAvatarImporter::IsCached(const FString& SourceHash) const
{
	if (SourceHash.IsEmpty())
	{
		return false;
	}

	const FString MetadataPath = FPaths::Combine(GetCacheDir(SourceHash), TEXT("metadata.json"));
	return FPlatformFileManager::Get().GetPlatformFile().FileExists(*MetadataPath);
}

bool UUWAvatarImporter::LoadFromCache(const FString& SourceHash)
{
	if (SourceHash.IsEmpty())
	{
		return false;
	}

	const FString MetadataPath = FPaths::Combine(GetCacheDir(SourceHash), TEXT("metadata.json"));

	FString JsonString;
	if (!FFileHelper::LoadFileToString(JsonString, *MetadataPath))
	{
		return false;
	}

	FUWAvatarImportMetadata CachedMetadata;
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(JsonString, &CachedMetadata))
	{
		UE_LOG(LogUWAvatar, Warning, TEXT("Failed to deserialize avatar metadata from cache: %s"), *MetadataPath);
		return false;
	}

	Metadata = MoveTemp(CachedMetadata);
	CurrentHash = SourceHash;

	UE_LOG(LogUWAvatar, Log, TEXT("Loaded avatar metadata from cache: %s"), *SourceHash);
	return true;
}

void UUWAvatarImporter::ClearCache(const FString& SourceHash)
{
	if (SourceHash.IsEmpty())
	{
		return;
	}

	const FString CacheDir = GetCacheDir(SourceHash);
	IPlatformFile& PlatformFile = FPlatformFileManager::Get().GetPlatformFile();

	if (PlatformFile.DirectoryExists(*CacheDir))
	{
		PlatformFile.DeleteDirectoryRecursively(*CacheDir);
		UE_LOG(LogUWAvatar, Log, TEXT("Cleared avatar cache: %s"), *SourceHash);
	}
}
