// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWEditorHttpServer.h"
#include "Creator/UWCreatorSubsystem.h"
#include "Creator/UWCommandHistory.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "IHttpRouter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Taxonomy/UWAssetTaxonomy.h"
#include "Taxonomy/UWMeshClassifier.h"
#include "Taxonomy/UWAutoWrapper.h"
#include "Taxonomy/UWTaxonomyTypes.h"

// ============================================================================
// Lifecycle
// ============================================================================

bool UUWEditorHttpServer::ShouldCreateSubsystem(UObject* Outer) const
{
	return true;
}

void UUWEditorHttpServer::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Initialized (not yet listening)"));
}

void UUWEditorHttpServer::Deinitialize()
{
	if (bIsRunning)
	{
		StopServer();
	}
	Super::Deinitialize();
}

// ============================================================================
// Server Start / Stop
// ============================================================================

void UUWEditorHttpServer::StartServer(int32 Port)
{
	if (bIsRunning)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWEditorHttpServer: Server already running on port %d"), ServerPort);
		return;
	}

	ServerPort = Port;

	FHttpServerModule& HttpServerModule = FHttpServerModule::Get();
	HttpRouter = HttpServerModule.GetHttpRouter(ServerPort);

	if (!HttpRouter.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Failed to get HTTP router for port %d"), ServerPort);
		return;
	}

	// Bind routes
	HttpRouter->BindRoute(FHttpPath(TEXT("/api/schema")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetSchema));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/catalog")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetCatalog));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/world")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetWorld));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/world")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostWorld));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/actors")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostActor));

	// Actor CRUD by ID — uses wildcard path
	HttpRouter->BindRoute(FHttpPath(TEXT("/api/actors/*")),
		EHttpServerRequestVerbs::VERB_DELETE,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleDeleteActor));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/actors/*")),
		EHttpServerRequestVerbs::VERB_PATCH,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePatchActor));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/actors/*")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetActor));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/connect")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostConnect));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/undo")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostUndo));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/redo")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostRedo));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/history")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetHistory));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/batch")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostBatch));

	// Taxonomy routes
	HttpRouter->BindRoute(FHttpPath(TEXT("/api/taxonomy/classify")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetTaxonomyClassify));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/taxonomy/wrap")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostTaxonomyWrap));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/taxonomy/rules")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetTaxonomyRules));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/taxonomy/rules")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostTaxonomyRules));

	HttpRouter->BindRoute(FHttpPath(TEXT("/api/taxonomy/mappings")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetTaxonomyMappings));

	// Register built-in paths for conflict detection
	RegisteredPaths.Add(TEXT("/api/schema"));
	RegisteredPaths.Add(TEXT("/api/catalog"));
	RegisteredPaths.Add(TEXT("/api/world"));
	RegisteredPaths.Add(TEXT("/api/actors"));
	RegisteredPaths.Add(TEXT("/api/actors/*"));
	RegisteredPaths.Add(TEXT("/api/connect"));
	RegisteredPaths.Add(TEXT("/api/undo"));
	RegisteredPaths.Add(TEXT("/api/redo"));
	RegisteredPaths.Add(TEXT("/api/history"));
	RegisteredPaths.Add(TEXT("/api/batch"));
	RegisteredPaths.Add(TEXT("/api/taxonomy/classify"));
	RegisteredPaths.Add(TEXT("/api/taxonomy/wrap"));
	RegisteredPaths.Add(TEXT("/api/taxonomy/rules"));
	RegisteredPaths.Add(TEXT("/api/taxonomy/mappings"));

	HttpServerModule.StartAllListeners();

	// Bind world change callback to invalidate cache
	UUWCreatorSubsystem* Creator = GetCreator();
	if (Creator)
	{
		Creator->OnWorldChanged.AddDynamic(this, &UUWEditorHttpServer::OnWorldChangedHandler);
	}

	bIsRunning = true;
	UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Listening on port %d"), ServerPort);
}

void UUWEditorHttpServer::StopServer()
{
	if (!bIsRunning)
	{
		return;
	}

	// Clean up provider routes before stopping
	for (auto& Pair : ProviderRegistrations)
	{
		for (const FHttpRouteHandle& Handle : Pair.Value.Handles)
		{
			if (Handle.IsValid())
			{
				HttpRouter->UnbindRoute(Handle);
			}
		}
	}
	ProviderRegistrations.Empty();
	RegisteredPaths.Empty();

	FHttpServerModule::Get().StopAllListeners();
	HttpRouter.Reset();

	// Unbind world change callback
	UUWCreatorSubsystem* Creator = GetCreator();
	if (Creator)
	{
		Creator->OnWorldChanged.RemoveDynamic(this, &UUWEditorHttpServer::OnWorldChangedHandler);
	}

	bIsRunning = false;
	UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Stopped"));
}

// ============================================================================
// Creator Access
// ============================================================================

UUWCreatorSubsystem* UUWEditorHttpServer::GetCreator() const
{
	const UGameInstance* GI = GetGameInstance();
	if (!GI)
	{
		return nullptr;
	}

	UWorld* World = GI->GetWorld();
	if (!World)
	{
		return nullptr;
	}

	return World->GetSubsystem<UUWCreatorSubsystem>();
}

// ============================================================================
// Response Caching
// ============================================================================

const FString& UUWEditorHttpServer::GetCachedWorldJson()
{
	if (bWorldCacheDirty)
	{
		UUWCreatorSubsystem* Creator = GetCreator();
		if (Creator)
		{
			CachedWorldJson = Creator->GetWorldJson();
		}
		else
		{
			CachedWorldJson = TEXT("{\"error\":\"Creator subsystem not available\"}");
		}
		bWorldCacheDirty = false;
	}
	return CachedWorldJson;
}

const FString& UUWEditorHttpServer::GetCachedSchemaJson()
{
	if (bSchemaCacheDirty)
	{
		UUWCreatorSubsystem* Creator = GetCreator();
		if (Creator)
		{
			CachedSchemaJson = Creator->GetSchema();
		}
		else
		{
			CachedSchemaJson = TEXT("{\"error\":\"Creator subsystem not available\"}");
		}
		bSchemaCacheDirty = false;
	}
	return CachedSchemaJson;
}

// ============================================================================
// Utility
// ============================================================================

FString UUWEditorHttpServer::ExtractActorIDFromPath(const FString& RelativePath)
{
	// Path is like /api/actors/Actor_0 — extract everything after the last /
	int32 LastSlash;
	if (RelativePath.FindLastChar(TEXT('/'), LastSlash))
	{
		return RelativePath.Mid(LastSlash + 1);
	}
	return RelativePath;
}

TSharedPtr<FJsonObject> UUWEditorHttpServer::ParseRequestBody(const FHttpServerRequest& Request)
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

FUWPropertyValue UUWEditorHttpServer::JsonToPropertyValue(const TSharedPtr<FJsonObject>& PropObj)
{
	if (!PropObj.IsValid())
	{
		return FUWPropertyValue::FromString(TEXT(""));
	}

	const FString Type = PropObj->GetStringField(TEXT("type"));
	const FString Value = PropObj->GetStringField(TEXT("value"));

	if (Type == TEXT("bool"))
	{
		return FUWPropertyValue::FromBool(Value.ToBool());
	}
	else if (Type == TEXT("int"))
	{
		return FUWPropertyValue::FromInt(FCString::Atoi(*Value));
	}
	else if (Type == TEXT("float"))
	{
		return FUWPropertyValue::FromFloat(FCString::Atof(*Value));
	}
	else if (Type == TEXT("vector"))
	{
		FVector Vec;
		Vec.InitFromString(Value);
		return FUWPropertyValue::FromVector(Vec);
	}
	else if (Type == TEXT("rotator"))
	{
		FRotator Rot;
		Rot.InitFromString(Value);
		return FUWPropertyValue::FromRotator(Rot);
	}
	else if (Type == TEXT("tag"))
	{
		return FUWPropertyValue::FromTag(FGameplayTag::RequestGameplayTag(FName(*Value)));
	}
	else if (Type == TEXT("class"))
	{
		return FUWPropertyValue::FromClass(Value);
	}

	// Default: string
	return FUWPropertyValue::FromString(Value);
}

void UUWEditorHttpServer::SendJsonResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Json)
{
	auto Response = FHttpServerResponse::Create(Json, TEXT("application/json"));
	Response->Code = static_cast<EHttpServerResponseCodes>(StatusCode);
	Response->Headers.Add(TEXT("Access-Control-Allow-Origin"), { TEXT("*") });
	OnComplete(MoveTemp(Response));
}

void UUWEditorHttpServer::SendErrorResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Message)
{
	const FString ErrorJson = FString::Printf(TEXT("{\"error\":\"%s\"}"), *Message.ReplaceCharWithEscapedChar());
	SendJsonResponse(OnComplete, StatusCode, ErrorJson);
}

// ============================================================================
// Route Handlers — Schema & Catalog
// ============================================================================

bool UUWEditorHttpServer::HandleGetSchema(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	SendJsonResponse(OnComplete, 200, GetCachedSchemaJson());
	return true;
}

bool UUWEditorHttpServer::HandleGetCatalog(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	SendJsonResponse(OnComplete, 200, Creator->GetClassCatalog());
	return true;
}

// ============================================================================
// Route Handlers — World
// ============================================================================

bool UUWEditorHttpServer::HandleGetWorld(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	SendJsonResponse(OnComplete, 200, GetCachedWorldJson());
	return true;
}

bool UUWEditorHttpServer::HandlePostWorld(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	if (Request.Body.Num() == 0)
	{
		SendErrorResponse(OnComplete, 400, TEXT("Empty request body"));
		return true;
	}

	const FString BodyString = FString(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Request.Body.GetData())));

	if (!Creator->LoadWorldFromJson(BodyString))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Failed to load world from JSON"));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

// ============================================================================
// Route Handlers — Actors
// ============================================================================

bool UUWEditorHttpServer::HandlePostActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	// Required: classPath
	if (!Body->HasField(TEXT("classPath")))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required field: classPath"));
		return true;
	}
	const FString ClassPath = Body->GetStringField(TEXT("classPath"));

	// Optional: location
	FVector Location = FVector::ZeroVector;
	const TSharedPtr<FJsonObject>* LocationObj;
	if (Body->TryGetObjectField(TEXT("location"), LocationObj))
	{
		Location.X = (*LocationObj)->GetNumberField(TEXT("x"));
		Location.Y = (*LocationObj)->GetNumberField(TEXT("y"));
		Location.Z = (*LocationObj)->GetNumberField(TEXT("z"));
	}

	// Optional: rotation
	FRotator Rotation = FRotator::ZeroRotator;
	const TSharedPtr<FJsonObject>* RotationObj;
	if (Body->TryGetObjectField(TEXT("rotation"), RotationObj))
	{
		Rotation.Pitch = (*RotationObj)->GetNumberField(TEXT("pitch"));
		Rotation.Yaw = (*RotationObj)->GetNumberField(TEXT("yaw"));
		Rotation.Roll = (*RotationObj)->GetNumberField(TEXT("roll"));
	}

	// Optional: properties
	TMap<FString, FUWPropertyValue> Properties;
	const TSharedPtr<FJsonObject>* PropertiesObj;
	if (Body->TryGetObjectField(TEXT("properties"), PropertiesObj))
	{
		for (const auto& Pair : (*PropertiesObj)->Values)
		{
			const TSharedPtr<FJsonObject>* PropValueObj;
			if (Pair.Value->TryGetObject(PropValueObj))
			{
				Properties.Add(Pair.Key, JsonToPropertyValue(*PropValueObj));
			}
			else
			{
				// Simple string value
				FString StrVal;
				if (Pair.Value->TryGetString(StrVal))
				{
					Properties.Add(Pair.Key, FUWPropertyValue::FromString(StrVal));
				}
			}
		}
	}

	const FString ActorID = Creator->SpawnActor(ClassPath, Location, Rotation, Properties);
	if (ActorID.IsEmpty())
	{
		SendErrorResponse(OnComplete, 500, TEXT("Failed to spawn actor"));
		return true;
	}

	InvalidateWorldCache();

	const FString ResponseJson = FString::Printf(TEXT("{\"success\":true,\"actorId\":\"%s\"}"), *ActorID);
	SendJsonResponse(OnComplete, 201, ResponseJson);
	return true;
}

bool UUWEditorHttpServer::HandleDeleteActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	const FString ActorID = ExtractActorIDFromPath(Request.RelativePath.GetPath());
	if (ActorID.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing actor ID in URL"));
		return true;
	}

	if (!Creator->DeleteActor(ActorID))
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found or could not be deleted"), *ActorID));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

bool UUWEditorHttpServer::HandlePatchActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	const FString ActorID = ExtractActorIDFromPath(Request.RelativePath.GetPath());
	if (ActorID.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing actor ID in URL"));
		return true;
	}

	// Verify actor exists
	AActor* Actor = Creator->FindActorByID(ActorID);
	if (!Actor)
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorID));
		return true;
	}

	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	// Apply transform if any transform fields are present
	const TSharedPtr<FJsonObject>* LocationObj;
	const TSharedPtr<FJsonObject>* RotationObj;
	const TSharedPtr<FJsonObject>* ScaleObj;

	const bool bHasLocation = Body->TryGetObjectField(TEXT("location"), LocationObj);
	const bool bHasRotation = Body->TryGetObjectField(TEXT("rotation"), RotationObj);
	const bool bHasScale = Body->TryGetObjectField(TEXT("scale"), ScaleObj);

	if (bHasLocation || bHasRotation || bHasScale)
	{
		// Start from current transform
		FVector Location = Actor->GetActorLocation();
		FRotator Rotation = Actor->GetActorRotation();
		FVector Scale = Actor->GetActorScale3D();

		if (bHasLocation)
		{
			Location.X = (*LocationObj)->GetNumberField(TEXT("x"));
			Location.Y = (*LocationObj)->GetNumberField(TEXT("y"));
			Location.Z = (*LocationObj)->GetNumberField(TEXT("z"));
		}

		if (bHasRotation)
		{
			Rotation.Pitch = (*RotationObj)->GetNumberField(TEXT("pitch"));
			Rotation.Yaw = (*RotationObj)->GetNumberField(TEXT("yaw"));
			Rotation.Roll = (*RotationObj)->GetNumberField(TEXT("roll"));
		}

		if (bHasScale)
		{
			Scale.X = (*ScaleObj)->GetNumberField(TEXT("x"));
			Scale.Y = (*ScaleObj)->GetNumberField(TEXT("y"));
			Scale.Z = (*ScaleObj)->GetNumberField(TEXT("z"));
		}

		if (!Creator->TransformActor(ActorID, Location, Rotation, Scale))
		{
			SendErrorResponse(OnComplete, 500, TEXT("Failed to apply transform"));
			return true;
		}
	}

	// Apply properties if present
	const TSharedPtr<FJsonObject>* PropertiesObj;
	if (Body->TryGetObjectField(TEXT("properties"), PropertiesObj))
	{
		for (const auto& Pair : (*PropertiesObj)->Values)
		{
			FUWPropertyValue PropValue;

			const TSharedPtr<FJsonObject>* PropValueObj;
			if (Pair.Value->TryGetObject(PropValueObj))
			{
				PropValue = JsonToPropertyValue(*PropValueObj);
			}
			else
			{
				FString StrVal;
				if (Pair.Value->TryGetString(StrVal))
				{
					PropValue = FUWPropertyValue::FromString(StrVal);
				}
			}

			if (!Creator->SetActorProperty(ActorID, Pair.Key, PropValue))
			{
				SendErrorResponse(OnComplete, 500,
					FString::Printf(TEXT("Failed to set property '%s' on actor '%s'"), *Pair.Key, *ActorID));
				return true;
			}
		}
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

bool UUWEditorHttpServer::HandleGetActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	const FString ActorID = ExtractActorIDFromPath(Request.RelativePath.GetPath());
	if (ActorID.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing actor ID in URL"));
		return true;
	}

	AActor* Actor = Creator->FindActorByID(ActorID);
	if (!Actor)
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorID));
		return true;
	}

	// Serialize actor to record, then to JSON
	const FUWActorRecord Record = UUWWorldSerializer::ActorToRecord(Actor);

	// Build JSON manually for the record
	TSharedRef<FJsonObject> JsonObj = MakeShared<FJsonObject>();
	JsonObj->SetStringField(TEXT("actorId"), Record.ActorID);
	JsonObj->SetStringField(TEXT("displayName"), Record.DisplayName);
	JsonObj->SetStringField(TEXT("classPath"), Record.ClassPath);

	// Location
	TSharedRef<FJsonObject> LocObj = MakeShared<FJsonObject>();
	LocObj->SetNumberField(TEXT("x"), Record.Location.X);
	LocObj->SetNumberField(TEXT("y"), Record.Location.Y);
	LocObj->SetNumberField(TEXT("z"), Record.Location.Z);
	JsonObj->SetObjectField(TEXT("location"), LocObj);

	// Rotation
	TSharedRef<FJsonObject> RotObj = MakeShared<FJsonObject>();
	RotObj->SetNumberField(TEXT("pitch"), Record.Rotation.Pitch);
	RotObj->SetNumberField(TEXT("yaw"), Record.Rotation.Yaw);
	RotObj->SetNumberField(TEXT("roll"), Record.Rotation.Roll);
	JsonObj->SetObjectField(TEXT("rotation"), RotObj);

	// Scale
	TSharedRef<FJsonObject> ScaleObj = MakeShared<FJsonObject>();
	ScaleObj->SetNumberField(TEXT("x"), Record.Scale.X);
	ScaleObj->SetNumberField(TEXT("y"), Record.Scale.Y);
	ScaleObj->SetNumberField(TEXT("z"), Record.Scale.Z);
	JsonObj->SetObjectField(TEXT("scale"), ScaleObj);

	// Properties
	TSharedRef<FJsonObject> PropsObj = MakeShared<FJsonObject>();
	for (const auto& Pair : Record.Properties)
	{
		TSharedRef<FJsonObject> PropObj = MakeShared<FJsonObject>();
		PropObj->SetStringField(TEXT("type"), Pair.Value.Type);
		PropObj->SetStringField(TEXT("value"), Pair.Value.StringValue);
		PropsObj->SetObjectField(Pair.Key, PropObj);
	}
	JsonObj->SetObjectField(TEXT("properties"), PropsObj);

	// Folder path
	if (!Record.FolderPath.IsEmpty())
	{
		JsonObj->SetStringField(TEXT("folderPath"), Record.FolderPath);
	}

	// Parent actor
	if (!Record.ParentActorID.IsEmpty())
	{
		JsonObj->SetStringField(TEXT("parentActorId"), Record.ParentActorID);
	}

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(JsonObj, Writer);

	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

// ============================================================================
// Route Handlers — Connections
// ============================================================================

bool UUWEditorHttpServer::HandlePostConnect(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	if (!Body->HasField(TEXT("sourceId")) || !Body->HasField(TEXT("targetId")))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required fields: sourceId, targetId"));
		return true;
	}
	const FString SourceID = Body->GetStringField(TEXT("sourceId"));
	const FString TargetID = Body->GetStringField(TEXT("targetId"));

	if (!Creator->ConnectPrimitives(SourceID, TargetID))
	{
		SendErrorResponse(OnComplete, 500, TEXT("Failed to connect primitives"));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

// ============================================================================
// Route Handlers — Undo / Redo / History
// ============================================================================

bool UUWEditorHttpServer::HandlePostUndo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	if (!Creator->Undo())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Nothing to undo"));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

bool UUWEditorHttpServer::HandlePostRedo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	if (!Creator->Redo())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Nothing to redo"));
		return true;
	}

	InvalidateWorldCache();
	SendJsonResponse(OnComplete, 200, TEXT("{\"success\":true}"));
	return true;
}

bool UUWEditorHttpServer::HandleGetHistory(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	UUWCommandHistory* History = Creator->GetCommandHistory();
	if (!History)
	{
		SendJsonResponse(OnComplete, 200, TEXT("{\"depth\":0,\"canUndo\":false,\"canRedo\":false,\"undoDescription\":\"\",\"redoDescription\":\"\"}"));
		return true;
	}

	TSharedRef<FJsonObject> JsonObj = MakeShared<FJsonObject>();
	JsonObj->SetNumberField(TEXT("depth"), History->GetHistoryDepth());
	JsonObj->SetBoolField(TEXT("canUndo"), History->CanUndo());
	JsonObj->SetBoolField(TEXT("canRedo"), History->CanRedo());
	JsonObj->SetStringField(TEXT("undoDescription"), History->GetUndoDescription());
	JsonObj->SetStringField(TEXT("redoDescription"), History->GetRedoDescription());

	FString OutputString;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(JsonObj, Writer);

	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

// ============================================================================
// Route Handlers — Batch
// ============================================================================

bool UUWEditorHttpServer::HandlePostBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWCreatorSubsystem* Creator = GetCreator();
	if (!Creator)
	{
		SendErrorResponse(OnComplete, 503, TEXT("Creator subsystem not available"));
		return true;
	}

	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	const FString Description = Body->GetStringField(TEXT("description"));

	const TArray<TSharedPtr<FJsonValue>>* CommandsArray;
	if (!Body->TryGetArrayField(TEXT("commands"), CommandsArray))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required field: commands (array)"));
		return true;
	}

	int32 SuccessCount = 0;

	for (int32 i = 0; i < CommandsArray->Num(); ++i)
	{
		const TSharedPtr<FJsonObject> CmdObj = (*CommandsArray)[i]->AsObject();
		if (!CmdObj.IsValid())
		{
			SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid command at index %d"), i));
			return true;
		}

		const FString Action = CmdObj->GetStringField(TEXT("action"));

		if (Action == TEXT("spawn"))
		{
			const FString ClassPath = CmdObj->GetStringField(TEXT("classPath"));

			FVector Location = FVector::ZeroVector;
			const TSharedPtr<FJsonObject>* LocationObj;
			if (CmdObj->TryGetObjectField(TEXT("location"), LocationObj))
			{
				Location.X = (*LocationObj)->GetNumberField(TEXT("x"));
				Location.Y = (*LocationObj)->GetNumberField(TEXT("y"));
				Location.Z = (*LocationObj)->GetNumberField(TEXT("z"));
			}

			FRotator Rotation = FRotator::ZeroRotator;
			const TSharedPtr<FJsonObject>* RotationObj;
			if (CmdObj->TryGetObjectField(TEXT("rotation"), RotationObj))
			{
				Rotation.Pitch = (*RotationObj)->GetNumberField(TEXT("pitch"));
				Rotation.Yaw = (*RotationObj)->GetNumberField(TEXT("yaw"));
				Rotation.Roll = (*RotationObj)->GetNumberField(TEXT("roll"));
			}

			TMap<FString, FUWPropertyValue> Properties;
			const TSharedPtr<FJsonObject>* PropertiesObj;
			if (CmdObj->TryGetObjectField(TEXT("properties"), PropertiesObj))
			{
				for (const auto& Pair : (*PropertiesObj)->Values)
				{
					const TSharedPtr<FJsonObject>* PropValueObj;
					if (Pair.Value->TryGetObject(PropValueObj))
					{
						Properties.Add(Pair.Key, JsonToPropertyValue(*PropValueObj));
					}
					else
					{
						FString StrVal;
						if (Pair.Value->TryGetString(StrVal))
						{
							Properties.Add(Pair.Key, FUWPropertyValue::FromString(StrVal));
						}
					}
				}
			}

			const FString ActorID = Creator->SpawnActor(ClassPath, Location, Rotation, Properties);
			if (ActorID.IsEmpty())
			{
				SendErrorResponse(OnComplete, 500,
					FString::Printf(TEXT("Batch failed at command %d: spawn '%s' failed"), i, *ClassPath));
				return true;
			}
		}
		else if (Action == TEXT("delete"))
		{
			const FString ActorID = CmdObj->GetStringField(TEXT("actorId"));
			if (!Creator->DeleteActor(ActorID))
			{
				SendErrorResponse(OnComplete, 500,
					FString::Printf(TEXT("Batch failed at command %d: delete '%s' failed"), i, *ActorID));
				return true;
			}
		}
		else if (Action == TEXT("transform"))
		{
			const FString ActorID = CmdObj->GetStringField(TEXT("actorId"));

			AActor* Actor = Creator->FindActorByID(ActorID);
			if (!Actor)
			{
				SendErrorResponse(OnComplete, 500,
					FString::Printf(TEXT("Batch failed at command %d: actor '%s' not found"), i, *ActorID));
				return true;
			}

			FVector Location = Actor->GetActorLocation();
			FRotator Rotation = Actor->GetActorRotation();
			FVector Scale = Actor->GetActorScale3D();

			const TSharedPtr<FJsonObject>* LocationObj;
			if (CmdObj->TryGetObjectField(TEXT("location"), LocationObj))
			{
				Location.X = (*LocationObj)->GetNumberField(TEXT("x"));
				Location.Y = (*LocationObj)->GetNumberField(TEXT("y"));
				Location.Z = (*LocationObj)->GetNumberField(TEXT("z"));
			}

			const TSharedPtr<FJsonObject>* RotationObj;
			if (CmdObj->TryGetObjectField(TEXT("rotation"), RotationObj))
			{
				Rotation.Pitch = (*RotationObj)->GetNumberField(TEXT("pitch"));
				Rotation.Yaw = (*RotationObj)->GetNumberField(TEXT("yaw"));
				Rotation.Roll = (*RotationObj)->GetNumberField(TEXT("roll"));
			}

			const TSharedPtr<FJsonObject>* ScaleObj;
			if (CmdObj->TryGetObjectField(TEXT("scale"), ScaleObj))
			{
				Scale.X = (*ScaleObj)->GetNumberField(TEXT("x"));
				Scale.Y = (*ScaleObj)->GetNumberField(TEXT("y"));
				Scale.Z = (*ScaleObj)->GetNumberField(TEXT("z"));
			}

			if (!Creator->TransformActor(ActorID, Location, Rotation, Scale))
			{
				SendErrorResponse(OnComplete, 500,
					FString::Printf(TEXT("Batch failed at command %d: transform '%s' failed"), i, *ActorID));
				return true;
			}
		}
		else if (Action == TEXT("setProperty"))
		{
			const FString ActorID = CmdObj->GetStringField(TEXT("actorId"));
			const FString PropertyName = CmdObj->GetStringField(TEXT("propertyName"));

			FUWPropertyValue PropValue;
			const TSharedPtr<FJsonObject>* PropValueObj;
			if (CmdObj->TryGetObjectField(TEXT("value"), PropValueObj))
			{
				PropValue = JsonToPropertyValue(*PropValueObj);
			}
			else if (CmdObj->HasField(TEXT("value")))
			{
				PropValue = FUWPropertyValue::FromString(CmdObj->GetStringField(TEXT("value")));
			}

			if (!Creator->SetActorProperty(ActorID, PropertyName, PropValue))
			{
				SendErrorResponse(OnComplete, 500,
					FString::Printf(TEXT("Batch failed at command %d: setProperty '%s.%s' failed"), i, *ActorID, *PropertyName));
				return true;
			}
		}
		else if (Action == TEXT("connect"))
		{
			const FString SourceID = CmdObj->GetStringField(TEXT("sourceId"));
			const FString TargetID = CmdObj->GetStringField(TEXT("targetId"));

			if (!Creator->ConnectPrimitives(SourceID, TargetID))
			{
				SendErrorResponse(OnComplete, 500,
					FString::Printf(TEXT("Batch failed at command %d: connect '%s' -> '%s' failed"), i, *SourceID, *TargetID));
				return true;
			}
		}
		else
		{
			SendErrorResponse(OnComplete, 400,
				FString::Printf(TEXT("Unknown action '%s' at command %d"), *Action, i));
			return true;
		}

		SuccessCount++;
	}

	InvalidateWorldCache();

	const FString ResponseJson = FString::Printf(TEXT("{\"success\":true,\"commandsExecuted\":%d}"), SuccessCount);
	SendJsonResponse(OnComplete, 200, ResponseJson);
	return true;
}

// ============================================================================
// Route Handlers — Taxonomy
// ============================================================================

bool UUWEditorHttpServer::HandleGetTaxonomyClassify(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	const FString MeshPath = Request.QueryParams.FindRef(TEXT("mesh"));
	if (MeshPath.IsEmpty())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing required query parameter: mesh"));
		return true;
	}

	UUWAssetTaxonomy* Taxonomy = GetGameInstance()->GetSubsystem<UUWAssetTaxonomy>();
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

bool UUWEditorHttpServer::HandlePostTaxonomyWrap(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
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
	const UGameInstance* GI = GetGameInstance();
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

	if (Result.bSuccess)
	{
		InvalidateWorldCache();
	}

	SendJsonResponse(OnComplete, Result.bSuccess ? 201 : 500, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandleGetTaxonomyRules(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWAssetTaxonomy* Taxonomy = GetGameInstance()->GetSubsystem<UUWAssetTaxonomy>();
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

bool UUWEditorHttpServer::HandlePostTaxonomyRules(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWAssetTaxonomy* Taxonomy = GetGameInstance()->GetSubsystem<UUWAssetTaxonomy>();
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

bool UUWEditorHttpServer::HandleGetTaxonomyMappings(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWAssetTaxonomy* Taxonomy = GetGameInstance()->GetSubsystem<UUWAssetTaxonomy>();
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
// Route Provider Registration
// ============================================================================

bool UUWEditorHttpServer::RegisterRouteProvider(IUWHttpRouteProvider* Provider)
{
	if (!Provider || !HttpRouter.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Cannot register provider - server not running or null provider"));
		return false;
	}

	TArray<IUWHttpRouteProvider::FRouteDefinition> Routes = Provider->GetRouteDefinitions();

	// Check for conflicts first
	for (const auto& Route : Routes)
	{
		if (RegisteredPaths.Contains(Route.Path))
		{
			UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Route conflict - '%s' already registered"), *Route.Path);
			return false;
		}
	}

	// Bind all routes — atomic: rollback on any failure
	FProviderRegistration Registration;
	for (const auto& Route : Routes)
	{
		FHttpRouteHandle Handle = HttpRouter->BindRoute(FHttpPath(Route.Path), Route.Verbs, Route.Handler);
		if (Handle.IsValid())
		{
			Registration.Handles.Add(Handle);
			Registration.Paths.Add(Route.Path);
			RegisteredPaths.Add(Route.Path);
			UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Registered route '%s'"), *Route.Path);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Failed to bind route '%s', rolling back provider"), *Route.Path);
			// Rollback already-bound routes
			for (const FHttpRouteHandle& BoundHandle : Registration.Handles)
			{
				if (BoundHandle.IsValid())
				{
					HttpRouter->UnbindRoute(BoundHandle);
				}
			}
			for (const FString& BoundPath : Registration.Paths)
			{
				RegisteredPaths.Remove(BoundPath);
			}
			return false;
		}
	}

	ProviderRegistrations.Add(Provider, MoveTemp(Registration));
	return true;
}

void UUWEditorHttpServer::UnregisterRouteProvider(IUWHttpRouteProvider* Provider)
{
	if (!Provider || !HttpRouter.IsValid())
	{
		return;
	}

	if (FProviderRegistration* Reg = ProviderRegistrations.Find(Provider))
	{
		for (const FHttpRouteHandle& Handle : Reg->Handles)
		{
			if (Handle.IsValid())
			{
				HttpRouter->UnbindRoute(Handle);
			}
		}
		for (const FString& Path : Reg->Paths)
		{
			RegisteredPaths.Remove(Path);
		}
		ProviderRegistrations.Remove(Provider);
		UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Unregistered route provider"));
	}
}
