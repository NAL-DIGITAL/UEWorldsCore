// Copyright NALWorlds Team. All Rights Reserved.

#include "Taxonomy/UWRemoteVisionClassifier.h"
#include "Taxonomy/UWAssetTaxonomy.h"
#include "Taxonomy/UWTaxonomyTags.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"

DEFINE_LOG_CATEGORY_STATIC(LogVisionClassifier, Log, All);

// ============================================================================
// UUWRemoteVisionClassifier — RequestClassification
// ============================================================================

void UUWRemoteVisionClassifier::RequestClassification(
	UStaticMesh* Mesh,
	UUWAssetTaxonomy* Taxonomy,
	const FOnVisionClassifyComplete& OnComplete)
{
	if (!Settings.bEnabled)
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Vision classification is disabled");
		OnComplete.ExecuteIfBound(Result, Mesh);
		return;
	}

	if (!Mesh)
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Null mesh");
		OnComplete.ExecuteIfBound(Result, Mesh);
		return;
	}

	// Render mesh thumbnail to base64 PNG
	FString Base64Image = RenderMeshThumbnail(Mesh);
	if (Base64Image.IsEmpty())
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Failed to render mesh thumbnail");
		OnComplete.ExecuteIfBound(Result, Mesh);
		return;
	}

	// Build taxonomy payload
	TArray<FString> Categories, Materials, Functions;
	BuildTaxonomyPayload(Taxonomy, Categories, Materials, Functions);

	// Send async HTTP request
	TWeakObjectPtr<UStaticMesh> WeakMesh(Mesh);
	FOnVisionClassifyComplete CapturedDelegate = OnComplete;

	SendClassifyRequest(
		Base64Image, Categories, Materials, Functions,
		Settings.ClassifyPath, Settings.ModelId, Mesh,
		[CapturedDelegate, WeakMesh](const FUWVisionClassifyResult& Result)
		{
			if (CapturedDelegate.IsBound())
			{
				CapturedDelegate.Execute(Result, WeakMesh.Get());
			}
		});
}

// ============================================================================
// UUWRemoteVisionClassifier — RequestClassificationFromBase64
// ============================================================================

void UUWRemoteVisionClassifier::RequestClassificationFromBase64(
	const FString& Base64Image,
	UUWAssetTaxonomy* Taxonomy,
	const FOnVisionClassifyComplete& OnComplete)
{
	if (!Settings.bEnabled)
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Vision classification is disabled");
		OnComplete.ExecuteIfBound(Result, nullptr);
		return;
	}

	if (Base64Image.IsEmpty())
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Empty image data");
		OnComplete.ExecuteIfBound(Result, nullptr);
		return;
	}

	TArray<FString> Categories, Materials, Functions;
	BuildTaxonomyPayload(Taxonomy, Categories, Materials, Functions);

	FOnVisionClassifyComplete CapturedDelegate = OnComplete;

	SendClassifyRequest(
		Base64Image, Categories, Materials, Functions,
		Settings.ClassifyPath, Settings.ModelId, nullptr,
		[CapturedDelegate](const FUWVisionClassifyResult& Result)
		{
			if (CapturedDelegate.IsBound())
			{
				CapturedDelegate.Execute(Result, nullptr);
			}
		});
}

// ============================================================================
// UUWRemoteVisionClassifier — C++ Lambda Overloads
// ============================================================================

void UUWRemoteVisionClassifier::RequestClassificationWithCallback(
	UStaticMesh* Mesh,
	UUWAssetTaxonomy* Taxonomy,
	TFunction<void(const FUWVisionClassifyResult&, UStaticMesh*)> OnComplete)
{
	if (!Settings.bEnabled)
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Vision classification is disabled");
		if (OnComplete) OnComplete(Result, Mesh);
		return;
	}

	if (!Mesh)
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Null mesh");
		if (OnComplete) OnComplete(Result, Mesh);
		return;
	}

	FString Base64Image = RenderMeshThumbnail(Mesh);
	if (Base64Image.IsEmpty())
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Failed to render mesh thumbnail");
		if (OnComplete) OnComplete(Result, Mesh);
		return;
	}

	TArray<FString> Categories, Materials, Functions;
	BuildTaxonomyPayload(Taxonomy, Categories, Materials, Functions);

	TWeakObjectPtr<UStaticMesh> WeakMesh(Mesh);

	SendClassifyRequest(
		Base64Image, Categories, Materials, Functions,
		Settings.ClassifyPath, Settings.ModelId, Mesh,
		[OnComplete, WeakMesh](const FUWVisionClassifyResult& Result)
		{
			if (OnComplete)
			{
				OnComplete(Result, WeakMesh.Get());
			}
		});
}

void UUWRemoteVisionClassifier::RequestClassificationFromBase64WithCallback(
	const FString& Base64Image,
	UUWAssetTaxonomy* Taxonomy,
	TFunction<void(const FUWVisionClassifyResult&)> OnComplete)
{
	if (!Settings.bEnabled)
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Vision classification is disabled");
		if (OnComplete) OnComplete(Result);
		return;
	}

	if (Base64Image.IsEmpty())
	{
		FUWVisionClassifyResult Result;
		Result.Error = TEXT("Empty image data");
		if (OnComplete) OnComplete(Result);
		return;
	}

	TArray<FString> Categories, Materials, Functions;
	BuildTaxonomyPayload(Taxonomy, Categories, Materials, Functions);

	SendClassifyRequest(
		Base64Image, Categories, Materials, Functions,
		Settings.ClassifyPath, Settings.ModelId, nullptr,
		[OnComplete](const FUWVisionClassifyResult& Result)
		{
			if (OnComplete)
			{
				OnComplete(Result);
			}
		});
}

// ============================================================================
// UUWRemoteVisionClassifier — RequestBenchmark
// ============================================================================

void UUWRemoteVisionClassifier::RequestBenchmark(
	UStaticMesh* Mesh,
	UUWAssetTaxonomy* Taxonomy)
{
	if (!Settings.bEnabled || !Mesh)
	{
		return;
	}

	FString Base64Image = RenderMeshThumbnail(Mesh);
	if (Base64Image.IsEmpty())
	{
		return;
	}

	TArray<FString> Categories, Materials, Functions;
	BuildTaxonomyPayload(Taxonomy, Categories, Materials, Functions);

	TWeakObjectPtr<UStaticMesh> WeakMesh(Mesh);
	TWeakObjectPtr<UUWRemoteVisionClassifier> WeakThis(this);

	SendClassifyRequest(
		Base64Image, Categories, Materials, Functions,
		Settings.BenchmarkPath, TEXT(""), Mesh,
		[WeakThis, WeakMesh](const FUWVisionClassifyResult& Result)
		{
			if (WeakThis.IsValid())
			{
				WeakThis->OnBenchmarkResult.Broadcast(Result, WeakMesh.Get());
			}
		});
}

// ============================================================================
// UUWRemoteVisionClassifier — VisionResultToTags
// ============================================================================

FGameplayTagContainer UUWRemoteVisionClassifier::VisionResultToTags(const FUWVisionClassifyResult& VisionResult)
{
	FGameplayTagContainer Tags;

	if (!VisionResult.bSuccess)
	{
		return Tags;
	}

	// Map matched categories to UW.Taxonomy.Category.* tags
	for (const FString& Cat : VisionResult.MatchedCategories)
	{
		// Try direct tag lookup: UW.Taxonomy.Category.<domain>.<Cat>
		// We search through all known category tags for a leaf match
		FString SearchName = Cat;
		SearchName.ReplaceInline(TEXT(" "), TEXT(""));

		// Try common category paths
		static const FString CategoryPrefixes[] = {
			TEXT("UW.Taxonomy.Category.Natural.Vegetation."),
			TEXT("UW.Taxonomy.Category.Natural.Rock."),
			TEXT("UW.Taxonomy.Category.Natural.Water."),
			TEXT("UW.Taxonomy.Category.Natural.Terrain."),
			TEXT("UW.Taxonomy.Category.Structure."),
			TEXT("UW.Taxonomy.Category.Furniture."),
			TEXT("UW.Taxonomy.Category.Prop."),
			TEXT("UW.Taxonomy.Category.Mechanical."),
			TEXT("UW.Taxonomy.Category.Lighting."),
			TEXT("UW.Taxonomy.Category.Vehicle."),
		};

		for (const FString& Prefix : CategoryPrefixes)
		{
			const FString FullTagName = Prefix + SearchName;
			const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*FullTagName), false);
			if (Tag.IsValid())
			{
				Tags.AddTag(Tag);
				break;
			}
		}
	}

	// Map matched materials to UW.Taxonomy.Material.* tags
	for (const FString& Mat : VisionResult.MatchedMaterials)
	{
		const FString FullTagName = FString::Printf(TEXT("UW.Taxonomy.Material.%s"), *Mat);
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*FullTagName), false);
		if (Tag.IsValid())
		{
			Tags.AddTag(Tag);
		}
	}

	// Map matched functions to UW.Taxonomy.Function.* tags
	for (const FString& Func : VisionResult.MatchedFunctions)
	{
		const FString FullTagName = FString::Printf(TEXT("UW.Taxonomy.Function.%s"), *Func);
		const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*FullTagName), false);
		if (Tag.IsValid())
		{
			Tags.AddTag(Tag);
		}
	}

	return Tags;
}

// ============================================================================
// UUWRemoteVisionClassifier — MergeVisionResult
// ============================================================================

FUWClassificationResult UUWRemoteVisionClassifier::MergeVisionResult(
	const FUWClassificationResult& RuleResult,
	const FUWVisionClassifyResult& VisionResult)
{
	FUWClassificationResult Merged = RuleResult;

	if (!VisionResult.bSuccess || VisionResult.Confidence < 0.1f)
	{
		return Merged;
	}

	const FGameplayTagContainer VisionTags = VisionResultToTags(VisionResult);
	Merged.Tags.AppendTags(VisionTags);

	// If rule-based had low confidence but vision is confident, boost
	if (RuleResult.Confidence < 0.3f && VisionResult.Confidence > 0.5f)
	{
		Merged.Confidence = FMath::Clamp(VisionResult.Confidence * 0.8f, 0.0f, 1.0f);

		// Use vision's primary category if rules didn't find one
		if (!RuleResult.PrimaryCategory.IsValid() && VisionResult.MatchedCategories.Num() > 0)
		{
			const FGameplayTagContainer VisionCatTags = VisionResultToTags(VisionResult);
			const FGameplayTag CategoryParent = FGameplayTag::RequestGameplayTag(
				FName(TEXT("UW.Taxonomy.Category")), false);
			if (CategoryParent.IsValid())
			{
				const FGameplayTagContainer FilteredCats = VisionCatTags.Filter(
					FGameplayTagContainer(CategoryParent));
				if (FilteredCats.Num() > 0)
				{
					// Take the first category tag as primary
					for (const FGameplayTag& CatTag : FilteredCats)
					{
						Merged.PrimaryCategory = CatTag;
						break;
					}
				}
			}
		}

		Merged.MatchedPatterns.Add(FString::Printf(
			TEXT("[vision:%s conf=%.2f] %s"),
			*VisionResult.ModelId, VisionResult.Confidence, *VisionResult.Caption));
	}
	else if (VisionResult.Confidence > 0.3f)
	{
		// Vision corroborates or adds to rule-based — small boost
		Merged.Confidence = FMath::Clamp(Merged.Confidence + 0.1f, 0.0f, 1.0f);
	}

	return Merged;
}

// ============================================================================
// UUWRemoteVisionClassifier — CheckBackendHealth
// ============================================================================

void UUWRemoteVisionClassifier::CheckBackendHealth()
{
	const FString Url = Settings.EndpointUrl + TEXT("/health");

	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
	HttpRequest->SetURL(Url);
	HttpRequest->SetVerb(TEXT("GET"));
	HttpRequest->SetTimeout(5.0f);

	TWeakObjectPtr<UUWRemoteVisionClassifier> WeakThis(this);
	HttpRequest->OnProcessRequestComplete().BindLambda(
		[WeakThis](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			if (WeakThis.IsValid())
			{
				WeakThis->bBackendAvailable = bConnectedSuccessfully
					&& Response.IsValid()
					&& Response->GetResponseCode() == 200;

				UE_LOG(LogVisionClassifier, Log,
					TEXT("Vision backend health: %s"),
					WeakThis->bBackendAvailable ? TEXT("OK") : TEXT("UNREACHABLE"));
			}
		});

	HttpRequest->ProcessRequest();
}

// ============================================================================
// UUWRemoteVisionClassifier — EncodeImageBase64
// ============================================================================

FString UUWRemoteVisionClassifier::EncodeImageBase64(const TArray<FColor>& Pixels, int32 Width, int32 Height)
{
	if (Pixels.Num() == 0 || Width <= 0 || Height <= 0)
	{
		return FString();
	}

	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	TSharedPtr<IImageWrapper> ImageWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);

	if (!ImageWrapper.IsValid())
	{
		return FString();
	}

	// FColor is BGRA — convert to RGBA for the image wrapper
	TArray<uint8> RawData;
	RawData.SetNumUninitialized(Width * Height * 4);
	for (int32 i = 0; i < Pixels.Num(); ++i)
	{
		RawData[i * 4 + 0] = Pixels[i].R;
		RawData[i * 4 + 1] = Pixels[i].G;
		RawData[i * 4 + 2] = Pixels[i].B;
		RawData[i * 4 + 3] = Pixels[i].A;
	}

	if (!ImageWrapper->SetRaw(RawData.GetData(), RawData.Num(), Width, Height, ERGBFormat::RGBA, 8))
	{
		return FString();
	}

	const TArray64<uint8> PngData = ImageWrapper->GetCompressed();
	return FBase64::Encode(PngData.GetData(), PngData.Num());
}

// ============================================================================
// UUWRemoteVisionClassifier — RenderMeshThumbnail
// ============================================================================

FString UUWRemoteVisionClassifier::LoadAndEncodeImageFile(const FString& FilePath) const
{
	TArray<uint8> FileData;
	if (!FFileHelper::LoadFileToArray(FileData, *FilePath))
	{
		return FString();
	}

	if (!Settings.bUseJPEG)
	{
		// Send PNG as-is
		return FBase64::Encode(FileData.GetData(), FileData.Num());
	}

	// Re-compress PNG → JPEG for smaller payload
	IImageWrapperModule& ImageWrapperModule = FModuleManager::LoadModuleChecked<IImageWrapperModule>(TEXT("ImageWrapper"));
	TSharedPtr<IImageWrapper> PngWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::PNG);
	if (!PngWrapper.IsValid() || !PngWrapper->SetCompressed(FileData.GetData(), FileData.Num()))
	{
		// Fallback: send raw PNG
		return FBase64::Encode(FileData.GetData(), FileData.Num());
	}

	TArray64<uint8> RawPixels;
	if (!PngWrapper->GetRaw(ERGBFormat::RGBA, 8, RawPixels))
	{
		return FBase64::Encode(FileData.GetData(), FileData.Num());
	}

	TSharedPtr<IImageWrapper> JpegWrapper = ImageWrapperModule.CreateImageWrapper(EImageFormat::JPEG);
	if (!JpegWrapper.IsValid())
	{
		return FBase64::Encode(FileData.GetData(), FileData.Num());
	}

	JpegWrapper->SetRaw(RawPixels.GetData(), RawPixels.Num(),
		PngWrapper->GetWidth(), PngWrapper->GetHeight(), ERGBFormat::RGBA, 8);
	const TArray64<uint8> JpegData = JpegWrapper->GetCompressed(Settings.JPEGQuality);

	UE_LOG(LogVisionClassifier, Log,
		TEXT("Compressed %s: PNG %lld bytes → JPEG %lld bytes (q%d)"),
		*FPaths::GetCleanFilename(FilePath),
		static_cast<int64>(FileData.Num()), static_cast<int64>(JpegData.Num()), Settings.JPEGQuality);

	return FBase64::Encode(JpegData.GetData(), JpegData.Num());
}

FString UUWRemoteVisionClassifier::RenderMeshThumbnail(UStaticMesh* Mesh) const
{
	if (!Mesh)
	{
		return FString();
	}

	const FString MeshName = Mesh->GetName();
	const FString DebugDir = FPaths::ProjectSavedDir() / TEXT("VisionTagger") / TEXT("Debug");

	// Strategy 1: Check if a pre-rendered front-view image exists (from VisionTagger)
	const FString PrerenderedPath = DebugDir / FString::Printf(TEXT("%s_Front_az0_el20.png"), *MeshName);
	if (FPaths::FileExists(PrerenderedPath))
	{
		FString Encoded = LoadAndEncodeImageFile(PrerenderedPath);
		if (!Encoded.IsEmpty())
		{
			UE_LOG(LogVisionClassifier, Log,
				TEXT("Using pre-rendered thumbnail: %s"), *PrerenderedPath);
			return Encoded;
		}
	}

	// Strategy 2: Find any matching PNG in the debug directory
	TArray<FString> FoundFiles;
	IFileManager::Get().FindFiles(FoundFiles, *DebugDir, TEXT("*.png"));
	for (const FString& File : FoundFiles)
	{
		if (File.Contains(MeshName))
		{
			FString Encoded = LoadAndEncodeImageFile(DebugDir / File);
			if (!Encoded.IsEmpty())
			{
				UE_LOG(LogVisionClassifier, Log,
					TEXT("Using debug image: %s"), *File);
				return Encoded;
			}
		}
	}

	UE_LOG(LogVisionClassifier, Warning,
		TEXT("No thumbnail found for mesh: %s. Render via 'vt.debug <path>' first."), *MeshName);
	return FString();
}

// ============================================================================
// UUWRemoteVisionClassifier — BuildTaxonomyPayload
// ============================================================================

void UUWRemoteVisionClassifier::BuildTaxonomyPayload(
	UUWAssetTaxonomy* Taxonomy,
	TArray<FString>& OutCategories,
	TArray<FString>& OutMaterials,
	TArray<FString>& OutFunctions) const
{
	// Categories — leaf names from the taxonomy tag hierarchy
	OutCategories = {
		TEXT("Tree"), TEXT("Bush"), TEXT("Flower"), TEXT("Grass"),
		TEXT("Boulder"), TEXT("Cliff"), TEXT("Pebble"),
		TEXT("Pond"), TEXT("River"),
		TEXT("Ground"), TEXT("Hill"),
		TEXT("Wall"), TEXT("Floor"), TEXT("Ceiling"), TEXT("Pillar"),
		TEXT("Stairs"), TEXT("Door"), TEXT("Window"), TEXT("Fence"),
		TEXT("Bridge"), TEXT("Arch"), TEXT("Roof"),
		TEXT("Chair"), TEXT("Table"), TEXT("Bed"), TEXT("Shelf"),
		TEXT("Cabinet"), TEXT("Chest"), TEXT("Bench"),
		TEXT("Container"), TEXT("Barrel"), TEXT("Crate"), TEXT("Pot"),
		TEXT("Weapon"), TEXT("Tool"), TEXT("Food"), TEXT("Book"),
		TEXT("Candle"), TEXT("Lantern"), TEXT("Sign"),
		TEXT("Lever"), TEXT("Button"), TEXT("Wheel"), TEXT("Gear"),
		TEXT("Pipe"), TEXT("Valve"),
		TEXT("Lamp"), TEXT("Torch"), TEXT("Chandelier"),
		TEXT("Fireplace"), TEXT("Campfire"),
		TEXT("Cart"), TEXT("Boat"), TEXT("Wagon"),
		TEXT("VendingMachine"), TEXT("Machine"), TEXT("Appliance"),
	};

	OutMaterials = {
		TEXT("Wood"), TEXT("Stone"), TEXT("Metal"), TEXT("Glass"),
		TEXT("Fabric"), TEXT("Crystal"), TEXT("Bone"), TEXT("Ice"),
	};

	OutFunctions = {
		TEXT("Destructible"), TEXT("Interactable"), TEXT("Container"),
		TEXT("Climbable"), TEXT("Sittable"), TEXT("LightSource"),
		TEXT("Physics"), TEXT("Hazard"), TEXT("Pickup"),
		TEXT("Blocking"), TEXT("Decoration"), TEXT("Switch"),
		TEXT("Door"), TEXT("Platform"),
	};
}

// ============================================================================
// UUWRemoteVisionClassifier — SendClassifyRequest
// ============================================================================

void UUWRemoteVisionClassifier::SendClassifyRequest(
	const FString& Base64Image,
	const TArray<FString>& Categories,
	const TArray<FString>& Materials,
	const TArray<FString>& Functions,
	const FString& ApiPath,
	const FString& ModelId,
	UStaticMesh* Mesh,
	TFunction<void(const FUWVisionClassifyResult&)> Callback)
{
	const FString Url = Settings.EndpointUrl + ApiPath;

	// Build JSON payload
	TSharedRef<FJsonObject> PayloadJson = MakeShared<FJsonObject>();
	PayloadJson->SetStringField(TEXT("image"), Base64Image);

	if (!ModelId.IsEmpty())
	{
		PayloadJson->SetStringField(TEXT("model_id"), ModelId);
	}

	// Taxonomy arrays
	TArray<TSharedPtr<FJsonValue>> CatArray;
	for (const FString& Cat : Categories)
	{
		CatArray.Add(MakeShared<FJsonValueString>(Cat));
	}
	PayloadJson->SetArrayField(TEXT("taxonomy_tags"), CatArray);

	TArray<TSharedPtr<FJsonValue>> MatArray;
	for (const FString& Mat : Materials)
	{
		MatArray.Add(MakeShared<FJsonValueString>(Mat));
	}
	PayloadJson->SetArrayField(TEXT("taxonomy_materials"), MatArray);

	TArray<TSharedPtr<FJsonValue>> FuncArray;
	for (const FString& Func : Functions)
	{
		FuncArray.Add(MakeShared<FJsonValueString>(Func));
	}
	PayloadJson->SetArrayField(TEXT("taxonomy_functions"), FuncArray);

	PayloadJson->SetStringField(TEXT("query"),
		TEXT("This is a 3D game asset mesh screenshot. Classify it accurately."));

	// Serialize to JSON string
	FString PayloadStr;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&PayloadStr);
	FJsonSerializer::Serialize(PayloadJson, Writer);

	// Create HTTP request
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
	HttpRequest->SetURL(Url);
	HttpRequest->SetVerb(TEXT("POST"));
	HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	HttpRequest->SetContentAsString(PayloadStr);
	HttpRequest->SetTimeout(Settings.TimeoutSeconds);

	// Add API key if configured
	if (!Settings.ApiKey.IsEmpty())
	{
		HttpRequest->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *Settings.ApiKey));
	}

	const FString CapturedModelId = ModelId;

	HttpRequest->OnProcessRequestComplete().BindLambda(
		[Callback, CapturedModelId](FHttpRequestPtr, FHttpResponsePtr Response, bool bConnectedSuccessfully)
		{
			FUWVisionClassifyResult Result;
			Result.ModelId = CapturedModelId;

			if (!bConnectedSuccessfully || !Response.IsValid())
			{
				Result.Error = TEXT("Failed to connect to vision backend");
				UE_LOG(LogVisionClassifier, Warning, TEXT("Vision backend unreachable"));
			}
			else if (Response->GetResponseCode() != 200)
			{
				Result.Error = FString::Printf(TEXT("HTTP %d: %s"),
					Response->GetResponseCode(),
					*Response->GetContentAsString().Left(200));
				UE_LOG(LogVisionClassifier, Warning,
					TEXT("Vision backend error: %s"), *Result.Error);
			}
			else
			{
				Result = ParseClassifyResponse(Response->GetContentAsString(), CapturedModelId);
			}

			if (Callback)
			{
				Callback(Result);
			}
		});

	UE_LOG(LogVisionClassifier, Log,
		TEXT("Sending vision classify request to %s (model=%s)"),
		*Url, *ModelId);

	HttpRequest->ProcessRequest();
}

// ============================================================================
// UUWRemoteVisionClassifier — ParseClassifyResponse
// ============================================================================

FUWVisionClassifyResult UUWRemoteVisionClassifier::ParseClassifyResponse(
	const FString& ResponseBody,
	const FString& ModelId)
{
	FUWVisionClassifyResult Result;
	Result.ModelId = ModelId;

	TSharedPtr<FJsonObject> RootJson;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseBody);

	if (!FJsonSerializer::Deserialize(Reader, RootJson) || !RootJson.IsValid())
	{
		Result.Error = TEXT("Invalid JSON response from vision backend");
		return Result;
	}

	// Parse results array (both /classify and /benchmark return "results": [...])
	const TArray<TSharedPtr<FJsonValue>>* ResultsArray;
	if (RootJson->TryGetArrayField(TEXT("results"), ResultsArray) && ResultsArray->Num() > 0)
	{
		// For /classify — take first result
		// For /benchmark — caller should iterate, but we return first
		const TSharedPtr<FJsonObject>& FirstResult = (*ResultsArray)[0]->AsObject();
		if (FirstResult.IsValid())
		{
			Result.ModelId = FirstResult->GetStringField(TEXT("model_id"));
			Result.Confidence = FirstResult->GetNumberField(TEXT("confidence"));
			Result.Caption = FirstResult->GetStringField(TEXT("caption"));
			Result.ProcessingTime = FirstResult->GetNumberField(TEXT("processing_time"));

			const TArray<TSharedPtr<FJsonValue>>* CatsArray;
			if (FirstResult->TryGetArrayField(TEXT("matched_categories"), CatsArray))
			{
				for (const auto& Val : *CatsArray)
				{
					Result.MatchedCategories.Add(Val->AsString());
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* MatsArray;
			if (FirstResult->TryGetArrayField(TEXT("matched_materials"), MatsArray))
			{
				for (const auto& Val : *MatsArray)
				{
					Result.MatchedMaterials.Add(Val->AsString());
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* FuncsArray;
			if (FirstResult->TryGetArrayField(TEXT("matched_functions"), FuncsArray))
			{
				for (const auto& Val : *FuncsArray)
				{
					Result.MatchedFunctions.Add(Val->AsString());
				}
			}

			Result.bSuccess = true;
		}
	}
	else
	{
		Result.Error = TEXT("No results in vision response");
	}

	return Result;
}
