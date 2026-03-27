// Copyright NALWorlds Team. All Rights Reserved.

#include "Routes/UWTaxonomyRouteProvider.h"
#include "Taxonomy/UWAssetTaxonomy.h"
#include "Taxonomy/UWMeshClassifier.h"
#include "Taxonomy/UWAutoWrapper.h"
#include "Taxonomy/UWTaxonomyTypes.h"
#include "Taxonomy/UWRemoteVisionClassifier.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"

// ============================================================================
// Vision Classifier Singleton (lazy, per-provider lifetime)
// ============================================================================

static TWeakObjectPtr<UUWRemoteVisionClassifier> GVisionClassifier;

static UUWRemoteVisionClassifier* GetOrCreateVisionClassifier(UObject* Outer)
{
	if (!GVisionClassifier.IsValid())
	{
		UUWRemoteVisionClassifier* VC = NewObject<UUWRemoteVisionClassifier>(Outer);
		VC->AddToRoot(); // prevent GC
		GVisionClassifier = VC;
	}
	return GVisionClassifier.Get();
}

// ============================================================================
// Construction / Destruction
// ============================================================================

FUWTaxonomyRouteProvider::FUWTaxonomyRouteProvider()
{
}

FUWTaxonomyRouteProvider::~FUWTaxonomyRouteProvider()
{
	// Clean up the vision classifier singleton if it was created through us
	if (GVisionClassifier.IsValid())
	{
		GVisionClassifier->RemoveFromRoot();
		GVisionClassifier.Reset();
	}
}

// ============================================================================
// Route Definitions
// ============================================================================

TArray<IUWHttpRouteProvider::FRouteDefinition> FUWTaxonomyRouteProvider::GetRouteDefinitions() const
{
	TArray<FRouteDefinition> Routes;

	FUWTaxonomyRouteProvider* MutableThis = const_cast<FUWTaxonomyRouteProvider*>(this);

	// --- Core taxonomy routes ---
	Routes.Add({TEXT("/api/taxonomy/classify"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWTaxonomyRouteProvider::HandleGetTaxonomyClassify)});
	Routes.Add({TEXT("/api/taxonomy/wrap"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWTaxonomyRouteProvider::HandlePostTaxonomyWrap)});
	Routes.Add({TEXT("/api/taxonomy/rules"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWTaxonomyRouteProvider::HandleGetTaxonomyRules)});
	Routes.Add({TEXT("/api/taxonomy/rules"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWTaxonomyRouteProvider::HandlePostTaxonomyRules)});
	Routes.Add({TEXT("/api/taxonomy/mappings"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWTaxonomyRouteProvider::HandleGetTaxonomyMappings)});

	// --- Vision taxonomy routes ---
	Routes.Add({TEXT("/api/taxonomy/vision/classify"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWTaxonomyRouteProvider::HandlePostTaxonomyVisionClassify)});
	Routes.Add({TEXT("/api/taxonomy/vision/health"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWTaxonomyRouteProvider::HandleGetTaxonomyVisionHealth)});
	Routes.Add({TEXT("/api/taxonomy/vision/settings"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWTaxonomyRouteProvider::HandleGetTaxonomyVisionSettings)});
	Routes.Add({TEXT("/api/taxonomy/vision/settings"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(MutableThis, &FUWTaxonomyRouteProvider::HandlePostTaxonomyVisionSettings)});

	return Routes;
}

// ============================================================================
// Utility
// ============================================================================

// Reference the CVar defined in UWEditorHttpServer.cpp
static IConsoleVariable* GetAllowedOriginCVar()
{
	return IConsoleManager::Get().FindConsoleVariable(TEXT("uw.EditorHttpAllowedOrigin"));
}

void FUWTaxonomyRouteProvider::SendJsonResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Json)
{
	auto Response = FHttpServerResponse::Create(Json, TEXT("application/json"));
	Response->Code = static_cast<EHttpServerResponseCodes>(StatusCode);

	FString Origin = TEXT("http://localhost");
	if (IConsoleVariable* CVar = GetAllowedOriginCVar())
	{
		Origin = CVar->GetString();
	}
	Response->Headers.Add(TEXT("Access-Control-Allow-Origin"), { Origin });
	Response->Headers.Add(TEXT("Access-Control-Allow-Headers"), { TEXT("Authorization, Content-Type") });
	Response->Headers.Add(TEXT("Access-Control-Allow-Methods"), { TEXT("GET, POST, PUT, PATCH, DELETE, OPTIONS") });

	OnComplete(MoveTemp(Response));
}

void FUWTaxonomyRouteProvider::SendErrorResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Message)
{
	const FString ErrorJson = FString::Printf(TEXT("{\"error\":\"%s\"}"), *Message.ReplaceCharWithEscapedChar());
	SendJsonResponse(OnComplete, StatusCode, ErrorJson);
}

TSharedPtr<FJsonObject> FUWTaxonomyRouteProvider::ParseRequestBody(const FHttpServerRequest& Request)
{
	if (Request.Body.Num() == 0)
	{
		return nullptr;
	}

	const FString BodyString = FString(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Request.Body.GetData())));

	TSharedPtr<FJsonObject> JsonObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(BodyString);
	if (!FJsonSerializer::Deserialize(Reader, JsonObject))
	{
		return nullptr;
	}

	return JsonObject;
}

// ============================================================================
// Core Taxonomy Handlers
// ============================================================================

bool FUWTaxonomyRouteProvider::HandleGetTaxonomyClassify(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	const FString MeshPath = Request.QueryParams.FindRef(TEXT("mesh"));
	if (MeshPath.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required query parameter: mesh"));
		return true;
	}

	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("GameInstance not available"));
		return true;
	}

	UUWAssetTaxonomy* Taxonomy = GI->GetSubsystem<UUWAssetTaxonomy>();
	if (!Taxonomy)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Taxonomy subsystem not available"));
		return true;
	}

	// Try to load the mesh for full classification (geometry + materials)
	UStaticMesh* Mesh = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, *MeshPath));

	FUWClassificationResult Result;
	if (Mesh)
	{
		Result = UUWMeshClassifier::ClassifyMesh(Mesh, Taxonomy);
	}
	else
	{
		// Mesh not loadable — fall back to name-only classification
		Result = UUWMeshClassifier::ClassifyByName(MeshPath, Taxonomy);
	}

	// Build response JSON
	TSharedRef<FJsonObject> JsonObj = MakeShared<FJsonObject>();

	// Tags array
	TArray<TSharedPtr<FJsonValue>> TagsArray;
	for (const FGameplayTag& Tag : Result.Tags)
	{
		TagsArray.Add(MakeShared<FJsonValueString>(Tag.ToString()));
	}
	JsonObj->SetArrayField(TEXT("tags"), TagsArray);

	JsonObj->SetNumberField(TEXT("confidence"), Result.Confidence);
	JsonObj->SetStringField(TEXT("recommendedClass"), Result.RecommendedWrapperClass.ToString());

	// Primary category
	if (Result.PrimaryCategory.IsValid())
	{
		JsonObj->SetStringField(TEXT("primaryCategory"), Result.PrimaryCategory.ToString());
	}

	// Size tag
	if (Result.SizeTag.IsValid())
	{
		JsonObj->SetStringField(TEXT("sizeTag"), Result.SizeTag.ToString());
	}

	// Matched patterns (for debugging)
	TArray<TSharedPtr<FJsonValue>> PatternsArray;
	for (const FString& Pattern : Result.MatchedPatterns)
	{
		PatternsArray.Add(MakeShared<FJsonValueString>(Pattern));
	}
	JsonObj->SetArrayField(TEXT("matchedPatterns"), PatternsArray);

	JsonObj->SetBoolField(TEXT("meshLoaded"), Mesh != nullptr);

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(JsonObj, Writer);

	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWTaxonomyRouteProvider::HandlePostTaxonomyWrap(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	if (!Body->HasField(TEXT("mesh")))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required field: mesh"));
		return true;
	}
	const FString MeshPath = Body->GetStringField(TEXT("mesh"));

	// Load mesh
	UStaticMesh* Mesh = Cast<UStaticMesh>(StaticLoadObject(UStaticMesh::StaticClass(), nullptr, *MeshPath));
	if (!Mesh)
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Could not load static mesh: %s"), *MeshPath));
		return true;
	}

	// Parse transform
	FVector Location = FVector::ZeroVector;
	const TSharedPtr<FJsonObject>* LocationObj;
	if (Body->TryGetObjectField(TEXT("location"), LocationObj))
	{
		Location.X = (*LocationObj)->GetNumberField(TEXT("x"));
		Location.Y = (*LocationObj)->GetNumberField(TEXT("y"));
		Location.Z = (*LocationObj)->GetNumberField(TEXT("z"));
	}

	FRotator Rotation = FRotator::ZeroRotator;
	const TSharedPtr<FJsonObject>* RotationObj;
	if (Body->TryGetObjectField(TEXT("rotation"), RotationObj))
	{
		Rotation.Pitch = (*RotationObj)->GetNumberField(TEXT("pitch"));
		Rotation.Yaw = (*RotationObj)->GetNumberField(TEXT("yaw"));
		Rotation.Roll = (*RotationObj)->GetNumberField(TEXT("roll"));
	}

	FVector Scale = FVector::OneVector;
	const TSharedPtr<FJsonObject>* ScaleObj;
	if (Body->TryGetObjectField(TEXT("scale"), ScaleObj))
	{
		Scale.X = (*ScaleObj)->GetNumberField(TEXT("x"));
		Scale.Y = (*ScaleObj)->GetNumberField(TEXT("y"));
		Scale.Z = (*ScaleObj)->GetNumberField(TEXT("z"));
	}

	// Wrap the mesh — pass the GameInstance as WorldContext
	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("GameInstance not available"));
		return true;
	}

	FUWWrapResult Result = UUWAutoWrapper::WrapMesh(GI, Mesh, Location, Rotation, Scale);

	// Build response JSON
	TSharedRef<FJsonObject> JsonObj = MakeShared<FJsonObject>();
	JsonObj->SetBoolField(TEXT("success"), Result.bSuccess);
	JsonObj->SetStringField(TEXT("actorId"), Result.ActorID);

	if (!Result.bSuccess)
	{
		JsonObj->SetStringField(TEXT("error"), Result.ErrorMessage);
	}

	// Classification info
	TSharedRef<FJsonObject> ClassObj = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> TagsArray;
	for (const FGameplayTag& Tag : Result.Classification.Tags)
	{
		TagsArray.Add(MakeShared<FJsonValueString>(Tag.ToString()));
	}
	ClassObj->SetArrayField(TEXT("tags"), TagsArray);
	ClassObj->SetNumberField(TEXT("confidence"), Result.Classification.Confidence);
	ClassObj->SetStringField(TEXT("recommendedClass"), Result.Classification.RecommendedWrapperClass.ToString());

	if (Result.Classification.PrimaryCategory.IsValid())
	{
		ClassObj->SetStringField(TEXT("primaryCategory"), Result.Classification.PrimaryCategory.ToString());
	}
	JsonObj->SetObjectField(TEXT("classification"), ClassObj);

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(JsonObj, Writer);

	SendJsonResponse(OnComplete, Result.bSuccess ? 201 : 500, OutputString);
	return true;
}

bool FUWTaxonomyRouteProvider::HandleGetTaxonomyRules(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("GameInstance not available"));
		return true;
	}

	UUWAssetTaxonomy* Taxonomy = GI->GetSubsystem<UUWAssetTaxonomy>();
	if (!Taxonomy)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Taxonomy subsystem not available"));
		return true;
	}

	const TArray<FUWTaxonomyRule>& Rules = Taxonomy->GetAllRules();

	TArray<TSharedPtr<FJsonValue>> RulesArray;
	for (const FUWTaxonomyRule& Rule : Rules)
	{
		TSharedRef<FJsonObject> RuleObj = MakeShared<FJsonObject>();
		RuleObj->SetStringField(TEXT("pattern"), Rule.NamePattern);
		RuleObj->SetNumberField(TEXT("priority"), Rule.Priority);

		// Tags
		TArray<TSharedPtr<FJsonValue>> TagsArray;
		for (const FGameplayTag& Tag : Rule.AssignedTags)
		{
			TagsArray.Add(MakeShared<FJsonValueString>(Tag.ToString()));
		}
		RuleObj->SetArrayField(TEXT("tags"), TagsArray);

		// Aspect ratio range
		TSharedRef<FJsonObject> AspectObj = MakeShared<FJsonObject>();
		AspectObj->SetNumberField(TEXT("min"), Rule.AspectRatioRange.X);
		AspectObj->SetNumberField(TEXT("max"), Rule.AspectRatioRange.Y);
		RuleObj->SetObjectField(TEXT("aspectRatioRange"), AspectObj);

		// Volume range
		TSharedRef<FJsonObject> VolumeObj = MakeShared<FJsonObject>();
		VolumeObj->SetNumberField(TEXT("min"), Rule.VolumeRange.X);
		VolumeObj->SetNumberField(TEXT("max"), Rule.VolumeRange.Y);
		RuleObj->SetObjectField(TEXT("volumeRange"), VolumeObj);

		// Required keywords
		if (Rule.RequiredKeywords.Num() > 0)
		{
			TArray<TSharedPtr<FJsonValue>> KeywordsArray;
			for (const FString& Keyword : Rule.RequiredKeywords)
			{
				KeywordsArray.Add(MakeShared<FJsonValueString>(Keyword));
			}
			RuleObj->SetArrayField(TEXT("requiredKeywords"), KeywordsArray);
		}

		// Excluded keywords
		if (Rule.ExcludedKeywords.Num() > 0)
		{
			TArray<TSharedPtr<FJsonValue>> ExcludedArray;
			for (const FString& Keyword : Rule.ExcludedKeywords)
			{
				ExcludedArray.Add(MakeShared<FJsonValueString>(Keyword));
			}
			RuleObj->SetArrayField(TEXT("excludedKeywords"), ExcludedArray);
		}

		RulesArray.Add(MakeShared<FJsonValueObject>(RuleObj));
	}

	TSharedRef<FJsonObject> ResponseObj = MakeShared<FJsonObject>();
	ResponseObj->SetArrayField(TEXT("rules"), RulesArray);
	ResponseObj->SetNumberField(TEXT("count"), Rules.Num());

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(ResponseObj, Writer);

	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWTaxonomyRouteProvider::HandlePostTaxonomyRules(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("GameInstance not available"));
		return true;
	}

	UUWAssetTaxonomy* Taxonomy = GI->GetSubsystem<UUWAssetTaxonomy>();
	if (!Taxonomy)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Taxonomy subsystem not available"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	if (!Body->HasField(TEXT("pattern")))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required field: pattern"));
		return true;
	}

	FUWTaxonomyRule NewRule;
	NewRule.NamePattern = Body->GetStringField(TEXT("pattern"));
	NewRule.Priority = Body->HasField(TEXT("priority")) ? static_cast<int32>(Body->GetNumberField(TEXT("priority"))) : 0;

	// Parse tags array
	const TArray<TSharedPtr<FJsonValue>>* TagsArray;
	if (Body->TryGetArrayField(TEXT("tags"), TagsArray))
	{
		for (const TSharedPtr<FJsonValue>& TagValue : *TagsArray)
		{
			FString TagString;
			if (TagValue->TryGetString(TagString))
			{
				FGameplayTag Tag = FGameplayTag::RequestGameplayTag(FName(*TagString), false);
				if (Tag.IsValid())
				{
					NewRule.AssignedTags.AddTag(Tag);
				}
			}
		}
	}

	if (NewRule.AssignedTags.Num() == 0)
	{
		SendErrorResponse(OnComplete, 400, TEXT("Rule must have at least one valid tag"));
		return true;
	}

	// Optional: required keywords
	const TArray<TSharedPtr<FJsonValue>>* RequiredArray;
	if (Body->TryGetArrayField(TEXT("requiredKeywords"), RequiredArray))
	{
		for (const TSharedPtr<FJsonValue>& Val : *RequiredArray)
		{
			FString Keyword;
			if (Val->TryGetString(Keyword))
			{
				NewRule.RequiredKeywords.Add(Keyword);
			}
		}
	}

	// Optional: excluded keywords
	const TArray<TSharedPtr<FJsonValue>>* ExcludedArray;
	if (Body->TryGetArrayField(TEXT("excludedKeywords"), ExcludedArray))
	{
		for (const TSharedPtr<FJsonValue>& Val : *ExcludedArray)
		{
			FString Keyword;
			if (Val->TryGetString(Keyword))
			{
				NewRule.ExcludedKeywords.Add(Keyword);
			}
		}
	}

	Taxonomy->RegisterRule(NewRule);

	const FString ResponseJson = FString::Printf(
		TEXT("{\"success\":true,\"pattern\":\"%s\",\"totalRules\":%d}"),
		*NewRule.NamePattern.ReplaceCharWithEscapedChar(),
		Taxonomy->GetRuleCount());
	SendJsonResponse(OnComplete, 201, ResponseJson);
	return true;
}

bool FUWTaxonomyRouteProvider::HandleGetTaxonomyMappings(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("GameInstance not available"));
		return true;
	}

	UUWAssetTaxonomy* Taxonomy = GI->GetSubsystem<UUWAssetTaxonomy>();
	if (!Taxonomy)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Taxonomy subsystem not available"));
		return true;
	}

	const TArray<FUWTagPropertyMapping>& Mappings = Taxonomy->GetTagPropertyMappings();

	TArray<TSharedPtr<FJsonValue>> MappingsArray;
	for (const FUWTagPropertyMapping& Mapping : Mappings)
	{
		TSharedRef<FJsonObject> MappingObj = MakeShared<FJsonObject>();
		MappingObj->SetStringField(TEXT("tag"), Mapping.TriggerTag.ToString());
		MappingObj->SetStringField(TEXT("wrapperClass"), Mapping.WrapperClass.ToString());
		MappingObj->SetBoolField(TEXT("enableCollision"), Mapping.bEnableCollision);
		MappingObj->SetBoolField(TEXT("enablePhysics"), Mapping.bEnablePhysics);
		MappingObj->SetStringField(TEXT("collisionProfile"), Mapping.CollisionProfile.ToString());

		// Default properties
		TSharedRef<FJsonObject> PropsObj = MakeShared<FJsonObject>();
		for (const auto& Pair : Mapping.DefaultProperties)
		{
			PropsObj->SetStringField(Pair.Key, Pair.Value);
		}
		MappingObj->SetObjectField(TEXT("defaultProperties"), PropsObj);

		MappingsArray.Add(MakeShared<FJsonValueObject>(MappingObj));
	}

	TSharedRef<FJsonObject> ResponseObj = MakeShared<FJsonObject>();
	ResponseObj->SetArrayField(TEXT("mappings"), MappingsArray);
	ResponseObj->SetNumberField(TEXT("count"), Mappings.Num());

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(ResponseObj, Writer);

	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

// ============================================================================
// Vision Taxonomy Handlers
// ============================================================================

bool FUWTaxonomyRouteProvider::HandlePostTaxonomyVisionClassify(
	const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	const FString MeshPath = Body->GetStringField(TEXT("mesh"));
	const FString DirectImage = Body->GetStringField(TEXT("image"));

	if (MeshPath.IsEmpty() && DirectImage.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Provide 'mesh' (asset path) or 'image' (base64 PNG/JPEG)"));
		return true;
	}

	UStaticMesh* Mesh = nullptr;
	if (!MeshPath.IsEmpty())
	{
		Mesh = Cast<UStaticMesh>(
			StaticLoadObject(UStaticMesh::StaticClass(), nullptr, *MeshPath));
		if (!Mesh && DirectImage.IsEmpty())
		{
			SendErrorResponse(OnComplete, 404,
				FString::Printf(TEXT("Could not load static mesh: %s"), *MeshPath));
			return true;
		}
	}

	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("GameInstance not available"));
		return true;
	}

	UUWAssetTaxonomy* Taxonomy = GI->GetSubsystem<UUWAssetTaxonomy>();
	UUWRemoteVisionClassifier* Vision = GetOrCreateVisionClassifier(GI);

	if (!Vision->Settings.bEnabled)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Vision classification is disabled. Enable via POST /api/taxonomy/vision/settings"));
		return true;
	}

	// Override model from request if specified
	FString RequestModelId = Body->GetStringField(TEXT("model_id"));
	if (!RequestModelId.IsEmpty())
	{
		Vision->Settings.ModelId = RequestModelId;
	}

	// Build response callback (shared between both paths)
	auto ResponseCallback = [OnComplete](const FUWVisionClassifyResult& Result, UStaticMesh* /*Mesh*/)
	{
		auto Json = MakeShared<FJsonObject>();
		Json->SetBoolField(TEXT("success"), Result.bSuccess);
		Json->SetStringField(TEXT("model_id"), Result.ModelId);
		Json->SetNumberField(TEXT("confidence"), Result.Confidence);
		Json->SetStringField(TEXT("caption"), Result.Caption);
		Json->SetNumberField(TEXT("processing_time"), Result.ProcessingTime);
		Json->SetStringField(TEXT("error"), Result.Error);

		TArray<TSharedPtr<FJsonValue>> CatArr;
		for (const FString& Cat : Result.MatchedCategories)
			CatArr.Add(MakeShared<FJsonValueString>(Cat));
		Json->SetArrayField(TEXT("matched_categories"), CatArr);

		TArray<TSharedPtr<FJsonValue>> MatArr;
		for (const FString& Mat : Result.MatchedMaterials)
			MatArr.Add(MakeShared<FJsonValueString>(Mat));
		Json->SetArrayField(TEXT("matched_materials"), MatArr);

		TArray<TSharedPtr<FJsonValue>> FuncArr;
		for (const FString& Func : Result.MatchedFunctions)
			FuncArr.Add(MakeShared<FJsonValueString>(Func));
		Json->SetArrayField(TEXT("matched_functions"), FuncArr);

		// Convert to taxonomy tags
		FGameplayTagContainer VisionTags = UUWRemoteVisionClassifier::VisionResultToTags(Result);
		TArray<TSharedPtr<FJsonValue>> TagArr;
		for (const FGameplayTag& Tag : VisionTags)
			TagArr.Add(MakeShared<FJsonValueString>(Tag.ToString()));
		Json->SetArrayField(TEXT("taxonomy_tags"), TagArr);

		FString OutputString;
		auto Writer = TJsonWriterFactory<>::Create(&OutputString);
		FJsonSerializer::Serialize(Json, Writer);
		SendJsonResponse(OnComplete, Result.bSuccess ? 200 : 502, OutputString);
	};

	if (!DirectImage.IsEmpty())
	{
		// Direct image path: client already has the image
		Vision->RequestClassificationFromBase64WithCallback(DirectImage, Taxonomy,
			[ResponseCallback](const FUWVisionClassifyResult& Result)
			{
				ResponseCallback(Result, nullptr);
			});
	}
	else
	{
		// Mesh path: render thumbnail -> send to backend
		Vision->RequestClassificationWithCallback(Mesh, Taxonomy, ResponseCallback);
	}
	return true;
}

bool FUWTaxonomyRouteProvider::HandleGetTaxonomyVisionHealth(
	const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("GameInstance not available"));
		return true;
	}

	UUWRemoteVisionClassifier* Vision = GetOrCreateVisionClassifier(GI);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("enabled"), Vision->Settings.bEnabled);
	Json->SetStringField(TEXT("endpoint"), Vision->Settings.EndpointUrl);
	Json->SetStringField(TEXT("model_id"), Vision->Settings.ModelId);
	Json->SetStringField(TEXT("provider"), Vision->Settings.Provider);
	Json->SetBoolField(TEXT("backend_available"), Vision->bBackendAvailable);

	// Trigger async health check for next time
	if (Vision->Settings.bEnabled)
	{
		Vision->CheckBackendHealth();
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWTaxonomyRouteProvider::HandleGetTaxonomyVisionSettings(
	const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("GameInstance not available"));
		return true;
	}

	UUWRemoteVisionClassifier* Vision = GetOrCreateVisionClassifier(GI);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("enabled"), Vision->Settings.bEnabled);
	Json->SetStringField(TEXT("endpoint_url"), Vision->Settings.EndpointUrl);
	Json->SetStringField(TEXT("classify_path"), Vision->Settings.ClassifyPath);
	Json->SetStringField(TEXT("benchmark_path"), Vision->Settings.BenchmarkPath);
	Json->SetStringField(TEXT("model_id"), Vision->Settings.ModelId);
	Json->SetNumberField(TEXT("timeout_seconds"), Vision->Settings.TimeoutSeconds);
	Json->SetNumberField(TEXT("vision_trigger_threshold"), Vision->Settings.VisionTriggerThreshold);
	Json->SetNumberField(TEXT("thumbnail_size"), Vision->Settings.ThumbnailSize);
	Json->SetStringField(TEXT("provider"), Vision->Settings.Provider);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool FUWTaxonomyRouteProvider::HandlePostTaxonomyVisionSettings(
	const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	UGameInstance* GI = GameInstance.Get();
	if (!GI)
	{
		SendErrorResponse(OnComplete, 503, TEXT("GameInstance not available"));
		return true;
	}

	UUWRemoteVisionClassifier* Vision = GetOrCreateVisionClassifier(GI);

	// Update any provided fields
	if (Body->HasField(TEXT("enabled")))
		Vision->Settings.bEnabled = Body->GetBoolField(TEXT("enabled"));
	if (Body->HasField(TEXT("endpoint_url")))
		Vision->Settings.EndpointUrl = Body->GetStringField(TEXT("endpoint_url"));
	if (Body->HasField(TEXT("model_id")))
		Vision->Settings.ModelId = Body->GetStringField(TEXT("model_id"));
	if (Body->HasField(TEXT("timeout_seconds")))
		Vision->Settings.TimeoutSeconds = Body->GetNumberField(TEXT("timeout_seconds"));
	if (Body->HasField(TEXT("vision_trigger_threshold")))
		Vision->Settings.VisionTriggerThreshold = Body->GetNumberField(TEXT("vision_trigger_threshold"));
	if (Body->HasField(TEXT("thumbnail_size")))
		Vision->Settings.ThumbnailSize = static_cast<int32>(Body->GetNumberField(TEXT("thumbnail_size")));
	if (Body->HasField(TEXT("provider")))
		Vision->Settings.Provider = Body->GetStringField(TEXT("provider"));
	if (Body->HasField(TEXT("api_key")))
		Vision->Settings.ApiKey = Body->GetStringField(TEXT("api_key"));
	if (Body->HasField(TEXT("classify_path")))
		Vision->Settings.ClassifyPath = Body->GetStringField(TEXT("classify_path"));
	if (Body->HasField(TEXT("benchmark_path")))
		Vision->Settings.BenchmarkPath = Body->GetStringField(TEXT("benchmark_path"));

	// Check backend health with new settings
	if (Vision->Settings.bEnabled)
	{
		Vision->CheckBackendHealth();
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	Json->SetStringField(TEXT("message"),
		FString::Printf(TEXT("Vision settings updated. Enabled=%s, Endpoint=%s, Model=%s"),
			Vision->Settings.bEnabled ? TEXT("true") : TEXT("false"),
			*Vision->Settings.EndpointUrl,
			*Vision->Settings.ModelId));

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}
