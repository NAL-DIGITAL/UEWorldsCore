// Copyright NALWorlds Team. All Rights Reserved.

#include "Metaverse/UWLevelPackager.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonSerializer.h"
#include "UEWorldsGameplay.h"

#if WITH_EDITOR
#include "Editor.h"
#include "AssetRegistry/AssetData.h"
#endif

TWeakObjectPtr<UUWLevelPackager> UUWLevelPackager::Instance = nullptr;

UUWLevelPackager::UUWLevelPackager()
{
	// Set default output directory
	OutputDirectory = FPaths::ProjectSavedDir() / TEXT("LevelPackages");

	// Default exclusions (engine and base game content)
	GlobalExcludePaths.Add(TEXT("/Engine/"));
	GlobalExcludePaths.Add(TEXT("/Game/Core/"));
	GlobalExcludePaths.Add(TEXT("/Game/System/"));

	// Find UnrealPak
	UnrealPakPath = FindUnrealPakPath();
}

UUWLevelPackager* UUWLevelPackager::Get(UObject* WorldContextObject)
{
	if (Instance.IsValid())
	{
		return Instance.Get();
	}

	UUWLevelPackager* Packager = NewObject<UUWLevelPackager>();
	Packager->AddToRoot(); // Prevent garbage collection
	Instance = Packager;

	return Packager;
}

void UUWLevelPackager::PackageLevel(const FUWLevelPackageInfo& PackageInfo,
	const FUWPackageProgressDelegate& OnProgress,
	const FUWPackageCompleteDelegate& OnComplete)
{
	if (IsPackaging())
	{
		FUWPackageResult Result;
		Result.bSuccess = false;
		Result.ErrorMessage = TEXT("Already packaging another level");
		OnComplete.ExecuteIfBound(Result);
		return;
	}

	CurrentProgressCallback = OnProgress;
	CurrentCompleteCallback = OnComplete;
	bCancelRequested = false;

	// Run async
	AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, [this, PackageInfo]()
	{
		FUWPackageResult Result = PackageLevelSync(PackageInfo);

		AsyncTask(ENamedThreads::GameThread, [this, Result]()
		{
			CompletePackaging(Result);
		});
	});
}

FUWPackageResult UUWLevelPackager::PackageLevelSync(const FUWLevelPackageInfo& PackageInfo)
{
	FUWPackageResult Result;

	// Validate
	FString ValidationError;
	if (!ValidateLevelForPackaging(PackageInfo.LevelPath, ValidationError))
	{
		Result.ErrorMessage = ValidationError;
		return Result;
	}

	// Ensure output directory exists
	IFileManager::Get().MakeDirectory(*OutputDirectory, true);

	// Stage 1: Collect assets
	UpdateProgress(EUWPackageStatus::Collecting, 0.0f, TEXT("Collecting assets..."));

	TArray<FString> Assets = CollectAssetsForPackaging(PackageInfo);
	if (bCancelRequested)
	{
		Result.ErrorMessage = TEXT("Cancelled by user");
		return Result;
	}

	if (Assets.Num() == 0)
	{
		Result.ErrorMessage = TEXT("No assets found for packaging");
		return Result;
	}

	CurrentProgress.TotalAssets = Assets.Num();
	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelPackager: Found %d assets to package"), Assets.Num());

	// Stage 2: Filter excluded assets
	Assets = FilterExcludedAssets(Assets, PackageInfo);
	UpdateProgress(EUWPackageStatus::Collecting, 0.2f, FString::Printf(TEXT("Filtered to %d assets"), Assets.Num()));

	// Stage 3: Create response file
	UpdateProgress(EUWPackageStatus::Packaging, 0.3f, TEXT("Creating package..."));

	FString WorldID = PackageInfo.WorldInfo.WorldID;
	if (WorldID.IsEmpty())
	{
		WorldID = FGuid::NewGuid().ToString(EGuidFormats::DigitsWithHyphens);
	}

	FString PackageDir = OutputDirectory / WorldID;
	IFileManager::Get().MakeDirectory(*PackageDir, true);

	FString ResponseFilePath = PackageDir / TEXT("response.txt");
	if (!CreateResponseFile(Assets, ResponseFilePath))
	{
		Result.ErrorMessage = TEXT("Failed to create response file");
		return Result;
	}

	// Stage 4: Run UnrealPak
	FString PakFileName = FString::Printf(TEXT("%s.pak"), *WorldID);
	FString PakFilePath = PackageDir / PakFileName;

	UpdateProgress(EUWPackageStatus::Packaging, 0.4f, TEXT("Running UnrealPak..."));

	if (!RunUnrealPak(ResponseFilePath, PakFilePath, PackageInfo.bCompress))
	{
		Result.ErrorMessage = TEXT("UnrealPak failed");
		return Result;
	}

	if (bCancelRequested)
	{
		// Clean up
		IFileManager::Get().Delete(*PakFilePath);
		Result.ErrorMessage = TEXT("Cancelled by user");
		return Result;
	}

	// Stage 5: Verify
	UpdateProgress(EUWPackageStatus::Verifying, 0.8f, TEXT("Verifying package..."));

	if (PackageInfo.bSignPackage)
	{
		Result.PackageHash = CalculateFileHash(PakFilePath);
	}

	// Stage 6: Generate manifest
	FUWPackageManifest Manifest;
	if (!GenerateManifest(PackageInfo, Assets, PakFilePath, Manifest))
	{
		Result.ErrorMessage = TEXT("Failed to generate manifest");
		return Result;
	}

	// Write manifest
	FString ManifestPath = PackageDir / TEXT("manifest.json");
	TSharedPtr<FJsonObject> ManifestJson = MakeShareable(new FJsonObject());
	ManifestJson->SetNumberField(TEXT("format_version"), Manifest.FormatVersion);
	ManifestJson->SetStringField(TEXT("world_id"), PackageInfo.WorldInfo.WorldID.IsEmpty() ? WorldID : PackageInfo.WorldInfo.WorldID);
	ManifestJson->SetStringField(TEXT("world_name"), PackageInfo.WorldInfo.WorldName.ToString());
	ManifestJson->SetStringField(TEXT("description"), PackageInfo.WorldInfo.Description.ToString());
	ManifestJson->SetStringField(TEXT("version"), PackageInfo.WorldInfo.Version);
	ManifestJson->SetStringField(TEXT("main_level"), PackageInfo.LevelPath.GetAssetPathString());
	ManifestJson->SetStringField(TEXT("package_hash"), Result.PackageHash);
	ManifestJson->SetNumberField(TEXT("package_size"), IFileManager::Get().FileSize(*PakFilePath));

	TArray<TSharedPtr<FJsonValue>> AssetsArray;
	for (const FString& Asset : Assets)
	{
		AssetsArray.Add(MakeShareable(new FJsonValueString(Asset)));
	}
	ManifestJson->SetArrayField(TEXT("assets"), AssetsArray);

	TArray<TSharedPtr<FJsonValue>> TagsArray;
	for (const FString& Tag : PackageInfo.WorldInfo.Tags)
	{
		TagsArray.Add(MakeShareable(new FJsonValueString(Tag)));
	}
	ManifestJson->SetArrayField(TEXT("tags"), TagsArray);

	FString ManifestContent;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ManifestContent);
	FJsonSerializer::Serialize(ManifestJson.ToSharedRef(), Writer);
	FFileHelper::SaveStringToFile(ManifestContent, *ManifestPath);

	// Clean up response file
	IFileManager::Get().Delete(*ResponseFilePath);

	// Build result
	Result.bSuccess = true;
	Result.PakFilePath = PakFilePath;
	Result.ManifestPath = ManifestPath;
	Result.FileSize = IFileManager::Get().FileSize(*PakFilePath);
	Result.IncludedAssets = Assets;

	UpdateProgress(EUWPackageStatus::Complete, 1.0f, TEXT("Packaging complete"));

	UE_LOG(LogUEWorldsGameplay, Log, TEXT("UWLevelPackager: Successfully packaged %s (%lld bytes)"),
		*WorldID, Result.FileSize);

	return Result;
}

void UUWLevelPackager::CancelPackaging()
{
	bCancelRequested = true;
}

bool UUWLevelPackager::ValidateLevelForPackaging(const FSoftObjectPath& LevelPath, FString& OutError)
{
	if (LevelPath.IsNull())
	{
		OutError = TEXT("Level path is empty");
		return false;
	}

	FString AssetPath = LevelPath.GetAssetPathString();

	// Check if level exists
#if WITH_EDITOR
	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	FAssetData AssetData = AssetRegistryModule.Get().GetAssetByObjectPath(FSoftObjectPath(AssetPath));
	if (!AssetData.IsValid())
	{
		OutError = FString::Printf(TEXT("Level not found: %s"), *AssetPath);
		return false;
	}
#endif

	// Check UnrealPak availability
	if (UnrealPakPath.IsEmpty() || !IFileManager::Get().FileExists(*UnrealPakPath))
	{
		OutError = TEXT("UnrealPak not found. This feature requires an installed engine.");
		return false;
	}

	return true;
}

TArray<FSoftObjectPath> UUWLevelPackager::GetLevelDependencies(const FSoftObjectPath& LevelPath)
{
	TArray<FSoftObjectPath> Dependencies;

#if WITH_EDITOR
	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
	IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

	TArray<FAssetIdentifier> FoundDependencies;
	// Create FAssetIdentifier from the package name (path without object name)
	FString PackageName = LevelPath.GetLongPackageName();
	AssetRegistry.GetDependencies(FAssetIdentifier(FName(*PackageName)), FoundDependencies);

	for (const FAssetIdentifier& Dep : FoundDependencies)
	{
		Dependencies.Add(FSoftObjectPath(Dep.PackageName.ToString()));
	}
#endif

	return Dependencies;
}

int64 UUWLevelPackager::EstimatePackageSize(const FUWLevelPackageInfo& PackageInfo)
{
	TArray<FString> Assets = CollectAssetsForPackaging(PackageInfo);
	Assets = FilterExcludedAssets(Assets, PackageInfo);

	int64 TotalSize = 0;

	for (const FString& AssetPath : Assets)
	{
		// Convert content path to file path
		FString FilePath = AssetPath;
		FilePath.ReplaceInline(TEXT("/Game/"), *FPaths::ProjectContentDir());
		FilePath += TEXT(".uasset");

		TotalSize += IFileManager::Get().FileSize(*FilePath);
	}

	// Account for PAK overhead and compression (rough estimate)
	if (PackageInfo.bCompress)
	{
		TotalSize = static_cast<int64>(TotalSize * 0.7); // Assume ~30% compression
	}

	return TotalSize;
}

bool UUWLevelPackager::ReadPackageManifest(const FString& PakPath, FUWPackageManifest& OutManifest)
{
	// Look for manifest in same directory
	FString ManifestPath = FPaths::GetPath(PakPath) / TEXT("manifest.json");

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

	TArray<TSharedPtr<FJsonValue>> AssetsArray = JsonObj->GetArrayField(TEXT("assets"));
	for (const TSharedPtr<FJsonValue>& Val : AssetsArray)
	{
		OutManifest.Assets.Add(Val->AsString());
	}

	TArray<TSharedPtr<FJsonValue>> TagsArray = JsonObj->GetArrayField(TEXT("tags"));
	for (const TSharedPtr<FJsonValue>& Val : TagsArray)
	{
		OutManifest.WorldInfo.Tags.Add(Val->AsString());
	}

	return true;
}

bool UUWLevelPackager::VerifyPackageIntegrity(const FString& PakPath)
{
	FUWPackageManifest Manifest;
	if (!ReadPackageManifest(PakPath, Manifest))
	{
		return false;
	}

	FString ActualHash = CalculateFileHash(PakPath);
	return ActualHash == Manifest.PackageHash;
}

bool UUWLevelPackager::CaptureLevelThumbnail(const FSoftObjectPath& LevelPath, const FString& OutputPath)
{
#if WITH_EDITOR
	// This would require editor functionality to capture a viewport screenshot
	// For now, we'll just return false - this should be implemented in editor module
	UE_LOG(LogUEWorldsGameplay, Warning, TEXT("UWLevelPackager: Thumbnail capture not yet implemented"));
#endif
	return false;
}

FString UUWLevelPackager::FindUnrealPakPath() const
{
	// Try to find UnrealPak in engine binaries
	FString EnginePath = FPaths::EngineDir();
	FString Platform;

#if PLATFORM_WINDOWS
	Platform = TEXT("Win64");
#elif PLATFORM_MAC
	Platform = TEXT("Mac");
#elif PLATFORM_LINUX
	Platform = TEXT("Linux");
#endif

	FString PakPath = EnginePath / TEXT("Binaries") / Platform / TEXT("UnrealPak");

#if PLATFORM_WINDOWS
	PakPath += TEXT(".exe");
#endif

	if (IFileManager::Get().FileExists(*PakPath))
	{
		return PakPath;
	}

	// Try development folder
	PakPath = EnginePath / TEXT("Binaries") / Platform / TEXT("UnrealPak-Cmd");
#if PLATFORM_WINDOWS
	PakPath += TEXT(".exe");
#endif

	if (IFileManager::Get().FileExists(*PakPath))
	{
		return PakPath;
	}

	return FString();
}

TArray<FString> UUWLevelPackager::CollectAssetsForPackaging(const FUWLevelPackageInfo& PackageInfo)
{
	TArray<FString> Assets;

	// Add main level
	Assets.Add(PackageInfo.LevelPath.GetAssetPathString());

	// Add explicit additional assets
	for (const FSoftObjectPath& AssetPath : PackageInfo.AdditionalAssets)
	{
		Assets.AddUnique(AssetPath.GetAssetPathString());
	}

	// Collect dependencies if requested
	if (PackageInfo.bIncludeReferences)
	{
#if WITH_EDITOR
		FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry");
		IAssetRegistry& AssetRegistry = AssetRegistryModule.Get();

		TSet<FString> ProcessedAssets;
		TArray<FString> AssetsToProcess = Assets;

		while (AssetsToProcess.Num() > 0)
		{
			FString CurrentAsset = AssetsToProcess.Pop();

			if (ProcessedAssets.Contains(CurrentAsset))
			{
				continue;
			}
			ProcessedAssets.Add(CurrentAsset);

			// Get dependencies - create FAssetIdentifier from package name
			TArray<FAssetIdentifier> Dependencies;
			AssetRegistry.GetDependencies(FAssetIdentifier(FName(*CurrentAsset)), Dependencies);

			for (const FAssetIdentifier& Dep : Dependencies)
			{
				FString DepPath = Dep.PackageName.ToString();
				if (!ProcessedAssets.Contains(DepPath))
				{
					AssetsToProcess.Add(DepPath);
					Assets.AddUnique(DepPath);
				}
			}

			// Update progress
			CurrentProgress.ProcessedAssets = ProcessedAssets.Num();
			if (ProcessedAssets.Num() % 10 == 0)
			{
				UpdateProgress(EUWPackageStatus::Collecting,
					FMath::Min(0.2f, ProcessedAssets.Num() / 1000.0f),
					FString::Printf(TEXT("Collecting assets... (%d found)"), Assets.Num()));
			}
		}
#endif
	}

	return Assets;
}

TArray<FString> UUWLevelPackager::FilterExcludedAssets(const TArray<FString>& Assets, const FUWLevelPackageInfo& PackageInfo)
{
	TArray<FString> FilteredAssets;

	for (const FString& Asset : Assets)
	{
		bool bExclude = false;

		// Check global exclusions
		for (const FString& ExcludePath : GlobalExcludePaths)
		{
			if (Asset.Contains(ExcludePath))
			{
				bExclude = true;
				break;
			}
		}

		// Check package-specific exclusions
		if (!bExclude)
		{
			for (const FString& ExcludePath : PackageInfo.ExcludedPaths)
			{
				if (Asset.Contains(ExcludePath))
				{
					bExclude = true;
					break;
				}
			}
		}

		if (!bExclude)
		{
			FilteredAssets.Add(Asset);
		}
	}

	return FilteredAssets;
}

bool UUWLevelPackager::CreateResponseFile(const TArray<FString>& Assets, const FString& ResponseFilePath)
{
	FString Content;

	for (const FString& Asset : Assets)
	{
		// Convert content path to file system path
		FString FilePath = Asset;

		// Handle /Game/ path
		if (FilePath.StartsWith(TEXT("/Game/")))
		{
			FilePath.ReplaceInline(TEXT("/Game/"), *(FPaths::ProjectContentDir()));
		}
		// Handle plugin paths
		else if (FilePath.StartsWith(TEXT("/")))
		{
			// Try to resolve plugin content path
			FString PluginName = FilePath;
			int32 SecondSlash = PluginName.Find(TEXT("/"), ESearchCase::CaseSensitive, ESearchDir::FromStart, 1);
			if (SecondSlash != INDEX_NONE)
			{
				PluginName = PluginName.Mid(1, SecondSlash - 1);
			}
		}

		// Add .uasset extension if needed
		if (!FilePath.EndsWith(TEXT(".uasset")) && !FilePath.EndsWith(TEXT(".umap")))
		{
			// Check if it's a map
			if (Asset.Contains(TEXT("Maps/")) || Asset.EndsWith(TEXT("_P")))
			{
				FilePath += TEXT(".umap");
			}
			else
			{
				FilePath += TEXT(".uasset");
			}
		}

		// UnrealPak format: "SourcePath" "DestPath"
		FString MountPoint = TEXT("../../../");
		Content += FString::Printf(TEXT("\"%s\" \"%s%s\"\n"), *FilePath, *MountPoint, *Asset);
	}

	return FFileHelper::SaveStringToFile(Content, *ResponseFilePath);
}

bool UUWLevelPackager::RunUnrealPak(const FString& ResponseFile, const FString& OutputPakPath, bool bCompress)
{
	if (UnrealPakPath.IsEmpty())
	{
		return false;
	}

	FString Arguments = FString::Printf(TEXT("\"%s\" -Create=\"%s\""),
		*OutputPakPath, *ResponseFile);

	if (bCompress)
	{
		Arguments += TEXT(" -compress");
	}

	int32 ReturnCode = -1;
	FString StdOut;
	FString StdErr;

	bool bSuccess = FPlatformProcess::ExecProcess(
		*UnrealPakPath,
		*Arguments,
		&ReturnCode,
		&StdOut,
		&StdErr
	);

	if (!bSuccess || ReturnCode != 0)
	{
		UE_LOG(LogUEWorldsGameplay, Error, TEXT("UWLevelPackager: UnrealPak failed with code %d: %s"), ReturnCode, *StdErr);
		return false;
	}

	return true;
}

bool UUWLevelPackager::GenerateManifest(const FUWLevelPackageInfo& PackageInfo, const TArray<FString>& Assets,
	const FString& PakPath, FUWPackageManifest& OutManifest)
{
	OutManifest.FormatVersion = 1;
	OutManifest.WorldInfo = PackageInfo.WorldInfo;
	OutManifest.MainLevelPath = PackageInfo.LevelPath.GetAssetPathString();
	OutManifest.PackageHash = CalculateFileHash(PakPath);
	OutManifest.Assets = Assets;
	OutManifest.CreatedAt = FDateTime::UtcNow();
	OutManifest.PackageSize = IFileManager::Get().FileSize(*PakPath);

	return true;
}

FString UUWLevelPackager::CalculateFileHash(const FString& FilePath) const
{
	TArray<uint8> FileData;
	if (!FFileHelper::LoadFileToArray(FileData, *FilePath))
	{
		return FString();
	}

	// Use SHA1 hash which is available across all UE versions
	FSHAHash Hash;
	FSHA1::HashBuffer(FileData.GetData(), FileData.Num(), Hash.Hash);

	return Hash.ToString();
}

void UUWLevelPackager::UpdateProgress(EUWPackageStatus Status, float Progress, const FString& Message)
{
	CurrentProgress.Status = Status;
	CurrentProgress.Progress = Progress;
	CurrentProgress.StatusMessage = Message;

	// Broadcast on game thread
	if (IsInGameThread())
	{
		CurrentProgressCallback.ExecuteIfBound(CurrentProgress);
		OnProgressChanged.Broadcast(CurrentProgress);
	}
	else
	{
		AsyncTask(ENamedThreads::GameThread, [this]()
		{
			CurrentProgressCallback.ExecuteIfBound(CurrentProgress);
			OnProgressChanged.Broadcast(CurrentProgress);
		});
	}
}

void UUWLevelPackager::CompletePackaging(const FUWPackageResult& Result)
{
	if (Result.bSuccess)
	{
		UpdateProgress(EUWPackageStatus::Complete, 1.0f, TEXT("Packaging complete"));
	}
	else
	{
		CurrentProgress.Status = EUWPackageStatus::Failed;
		CurrentProgress.ErrorMessage = Result.ErrorMessage;
		CurrentProgressCallback.ExecuteIfBound(CurrentProgress);
		OnProgressChanged.Broadcast(CurrentProgress);
	}

	CurrentCompleteCallback.ExecuteIfBound(Result);

	// Reset
	CurrentProgressCallback.Clear();
	CurrentCompleteCallback.Clear();
	CurrentProgress = FUWPackageProgress();
}
