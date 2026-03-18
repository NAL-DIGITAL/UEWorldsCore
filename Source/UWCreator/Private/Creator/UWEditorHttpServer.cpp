// Copyright NALWorlds Team. All Rights Reserved.

#include "Creator/UWEditorHttpServer.h"
#include "Creator/UWCreatorSubsystem.h"
#include "Creator/UWCommandHistory.h"
#include "Creator/UWWorldSerializer.h"
#include "Creator/UWWorldFormat.h"
#include "Creator/UWCreatorPawn.h"
#include "IHttpRouter.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "Taxonomy/UWAssetTaxonomy.h"
#include "Taxonomy/UWMeshClassifier.h"
#include "Taxonomy/UWAutoWrapper.h"
#include "Taxonomy/UWTaxonomyTypes.h"
#include "Taxonomy/UWRemoteVisionClassifier.h"
#include "Character/UWCharacter.h"
#include "Character/UWCharacterTypes.h"
#include "GameModes/UWGameModeBase.h"
#include "GameModes/UWGameStateBase.h"
#include "GameModes/UWPlayerState.h"
#include "GameModes/UWScoreTypes.h"
#include "Quest/UWQuestComponent.h"
#include "Quest/UWQuestTypes.h"
#include "Quest/UWQuest.h"
#include "Inventory/UWInventoryComponent.h"
#include "Inventory/UWInventoryTypes.h"
#include "Inventory/UWItem.h"
#include "GAS/UWAbilitySystemComponent.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "AIController.h"
#include "Blueprint/AIBlueprintHelperLibrary.h"

// ============================================================================
// CVar for auto-start
// ============================================================================

static TAutoConsoleVariable<int32> CVarHttpPort(
	TEXT("uw.EditorHttpPort"),
	8090,
	TEXT("Port for the UW Editor HTTP server. Set to 0 to disable auto-start."),
	ECVF_Default);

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

	const int32 Port = CVarHttpPort.GetValueOnGameThread();
	if (Port > 0)
	{
		StartServer(Port);
	}
	else
	{
		UE_LOG(LogTemp, Log, TEXT("UWEditorHttpServer: Auto-start disabled (uw.EditorHttpPort = 0)"));
	}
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

	// Helper lambda: bind route and store handle
	auto BindAndStore = [this](const TCHAR* Path, EHttpServerRequestVerbs Verbs, FHttpRequestHandler Handler)
	{
		FHttpRouteHandle Handle = HttpRouter->BindRoute(FHttpPath(Path), Verbs, Handler);
		if (Handle.IsValid())
		{
			BuiltinRouteHandles.Add(Handle);
			RegisteredPaths.Add(Path);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("UWEditorHttpServer: Failed to bind route '%s'"), Path);
		}
	};

	// --- Creator / World routes ---
	BindAndStore(TEXT("/api/schema"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetSchema));
	BindAndStore(TEXT("/api/catalog"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetCatalog));
	BindAndStore(TEXT("/api/world"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetWorld));
	BindAndStore(TEXT("/api/world"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostWorld));
	BindAndStore(TEXT("/api/actors"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostActor));
	BindAndStore(TEXT("/api/actors/*"), EHttpServerRequestVerbs::VERB_DELETE,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleDeleteActor));
	BindAndStore(TEXT("/api/actors/*"), EHttpServerRequestVerbs::VERB_PATCH,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePatchActor));
	BindAndStore(TEXT("/api/actors/*"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetActor));
	BindAndStore(TEXT("/api/connect"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostConnect));
	BindAndStore(TEXT("/api/undo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostUndo));
	BindAndStore(TEXT("/api/redo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostRedo));
	BindAndStore(TEXT("/api/history"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetHistory));
	BindAndStore(TEXT("/api/batch"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostBatch));

	// --- Taxonomy routes ---
	BindAndStore(TEXT("/api/taxonomy/classify"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetTaxonomyClassify));
	BindAndStore(TEXT("/api/taxonomy/wrap"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostTaxonomyWrap));
	BindAndStore(TEXT("/api/taxonomy/rules"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetTaxonomyRules));
	BindAndStore(TEXT("/api/taxonomy/rules"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostTaxonomyRules));
	BindAndStore(TEXT("/api/taxonomy/mappings"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetTaxonomyMappings));

	// --- Vision taxonomy routes ---
	BindAndStore(TEXT("/api/taxonomy/vision/classify"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostTaxonomyVisionClassify));
	BindAndStore(TEXT("/api/taxonomy/vision/health"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetTaxonomyVisionHealth));
	BindAndStore(TEXT("/api/taxonomy/vision/settings"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetTaxonomyVisionSettings));
	BindAndStore(TEXT("/api/taxonomy/vision/settings"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostTaxonomyVisionSettings));

	// --- Game state routes ---
	BindAndStore(TEXT("/api/game/state"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetGameState));
	BindAndStore(TEXT("/api/game/mode"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetGameMode));
	BindAndStore(TEXT("/api/game/setMode"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostGameSetMode));
	BindAndStore(TEXT("/api/game/scores"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetGameScores));
	BindAndStore(TEXT("/api/game/quests"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetGameQuests));

	// --- Player routes ---
	BindAndStore(TEXT("/api/player/status"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetPlayerStatus));
	BindAndStore(TEXT("/api/player/moveTo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostPlayerMoveTo));
	BindAndStore(TEXT("/api/player/lookAt"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostPlayerLookAt));
	BindAndStore(TEXT("/api/player/interact"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostPlayerInteract));
	BindAndStore(TEXT("/api/player/useAbility"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostPlayerUseAbility));
	BindAndStore(TEXT("/api/player/useItem"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostPlayerUseItem));
	BindAndStore(TEXT("/api/player/attack"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostPlayerAttack));

	// --- Observer routes ---
	BindAndStore(TEXT("/api/observer/spawn"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostObserverSpawn));
	BindAndStore(TEXT("/api/observer/moveTo"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostObserverMoveTo));
	BindAndStore(TEXT("/api/observer/lookAt"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostObserverLookAt));
	BindAndStore(TEXT("/api/observer/orbit"), EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandlePostObserverOrbit));
	BindAndStore(TEXT("/api/observer/screenshot"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetObserverScreenshot));
	BindAndStore(TEXT("/api/observer/status"), EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleGetObserverStatus));
	BindAndStore(TEXT("/api/observer"), EHttpServerRequestVerbs::VERB_DELETE,
		FHttpRequestHandler::CreateUObject(this, &UUWEditorHttpServer::HandleDeleteObserver));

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

	// Clean up provider routes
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

	// Unbind built-in routes (instead of StopAllListeners which kills ALL HTTP listeners)
	for (const FHttpRouteHandle& Handle : BuiltinRouteHandles)
	{
		if (Handle.IsValid())
		{
			HttpRouter->UnbindRoute(Handle);
		}
	}
	BuiltinRouteHandles.Empty();
	RegisteredPaths.Empty();

	// Destroy observer pawn if we spawned one
	if (ObserverPawn.IsValid())
	{
		ObserverPawn->Destroy();
		ObserverPawn.Reset();
	}

	// Release router reference (don't call StopAllListeners — other subsystems may use it)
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

// ============================================================================
// Observer Helper
// ============================================================================

AUWCreatorPawn* UUWEditorHttpServer::GetOrFindObserverPawn() const
{
	if (ObserverPawn.IsValid())
	{
		return ObserverPawn.Get();
	}

	// Fallback: use the creator mode default pawn
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World) return nullptr;

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC) return nullptr;

	return Cast<AUWCreatorPawn>(PC->GetPawn());
}

// ============================================================================
// Game State Handlers
// ============================================================================

extern ENGINE_API float GAverageFPS;

bool UUWEditorHttpServer::HandleGetGameState(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetStringField(TEXT("mapName"), World->GetMapName());
	Json->SetNumberField(TEXT("playerCount"), World->GetNumPlayerControllers());
	Json->SetNumberField(TEXT("fps"), GAverageFPS);

	// UW-specific match state
	AUWGameStateBase* UWGS = Cast<AUWGameStateBase>(World->GetGameState());
	if (UWGS)
	{
		Json->SetNumberField(TEXT("elapsedTime"), UWGS->GetElapsedMatchTime());
		Json->SetNumberField(TEXT("remainingTime"), UWGS->GetRemainingMatchTime());

		static const TCHAR* MatchStateNames[] = {
			TEXT("WaitingToStart"), TEXT("Warmup"), TEXT("InProgress"),
			TEXT("PostMatch"), TEXT("Transitioning")
		};
		int32 StateIdx = static_cast<int32>(UWGS->GetMatchState());
		Json->SetStringField(TEXT("matchState"),
			(StateIdx >= 0 && StateIdx < 5) ? MatchStateNames[StateIdx] : TEXT("Unknown"));
	}
	else
	{
		Json->SetNumberField(TEXT("elapsedTime"), World->GetTimeSeconds());
		Json->SetNumberField(TEXT("remainingTime"), -1);
		Json->SetStringField(TEXT("matchState"), TEXT("Unknown"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandleGetGameMode(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	auto Json = MakeShared<FJsonObject>();
	AGameModeBase* GM = World->GetAuthGameMode();
	if (GM)
	{
		Json->SetStringField(TEXT("className"), GM->GetClass()->GetName());
		Json->SetStringField(TEXT("classPath"), GM->GetClass()->GetPathName());

		AUWGameModeBase* UWGM = Cast<AUWGameModeBase>(GM);
		if (UWGM)
		{
			Json->SetBoolField(TEXT("isTeamGame"), UWGM->IsTeamGame());
			Json->SetNumberField(TEXT("numTeams"), UWGM->NumTeams);
			Json->SetNumberField(TEXT("respawnDelay"), UWGM->RespawnDelay);
			Json->SetNumberField(TEXT("warmupTime"), UWGM->WarmupTime);
			Json->SetNumberField(TEXT("minPlayersToStart"), UWGM->MinPlayersToStart);
		}
	}
	else
	{
		Json->SetStringField(TEXT("className"), TEXT("None"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandlePostGameSetMode(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	// Changing game mode requires server travel — not safe to do mid-game.
	// Return current mode info and indicate that mode change requires map reload.
	SendErrorResponse(OnComplete, 501, TEXT("Game mode change requires map reload. Use ServerTravel or PIE restart."));
	return true;
}

bool UUWEditorHttpServer::HandleGetGameScores(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	auto Json = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> PlayersArray;
	TArray<TSharedPtr<FJsonValue>> TeamsArray;

	AUWGameStateBase* UWGS = Cast<AUWGameStateBase>(World->GetGameState());
	if (UWGS)
	{
		// Player scores
		TArray<AUWPlayerState*> PlayerStates = UWGS->GetAllUWPlayerStates();
		for (AUWPlayerState* PS : PlayerStates)
		{
			if (!PS) continue;
			auto PJson = MakeShared<FJsonObject>();
			PJson->SetStringField(TEXT("name"), PS->GetPlayerName());
			PJson->SetNumberField(TEXT("score"), PS->GetTotalScore());
			PJson->SetNumberField(TEXT("kills"), PS->GetKills());
			PJson->SetNumberField(TEXT("deaths"), PS->GetDeaths());
			PJson->SetNumberField(TEXT("assists"), PS->GetAssists());
			PJson->SetNumberField(TEXT("team"), PS->GetTeamId());
			PJson->SetNumberField(TEXT("kdRatio"), PS->GetKDRatio());
			PlayersArray.Add(MakeShared<FJsonValueObject>(PJson));
		}

		// Team scores
		if (UWGS->IsTeamGame())
		{
			for (int32 i = 1; i <= UWGS->GetNumTeams(); ++i)
			{
				FUWTeamStats TS = UWGS->GetTeamStats(i);
				auto TJson = MakeShared<FJsonObject>();
				TJson->SetNumberField(TEXT("teamId"), TS.TeamId);
				TJson->SetNumberField(TEXT("score"), TS.Score);
				TJson->SetNumberField(TEXT("kills"), TS.Kills);
				TJson->SetNumberField(TEXT("deaths"), TS.Deaths);
				TeamsArray.Add(MakeShared<FJsonValueObject>(TJson));
			}
		}
	}
	else
	{
		// Fallback: iterate player states manually
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (!PC || !PC->PlayerState) continue;
			auto PJson = MakeShared<FJsonObject>();
			PJson->SetStringField(TEXT("name"), PC->PlayerState->GetPlayerName());
			PJson->SetNumberField(TEXT("score"), PC->PlayerState->GetScore());
			PlayersArray.Add(MakeShared<FJsonValueObject>(PJson));
		}
	}

	Json->SetArrayField(TEXT("players"), PlayersArray);
	Json->SetArrayField(TEXT("teams"), TeamsArray);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandleGetGameQuests(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	// Find the local player's character and quest component
	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;

	UUWQuestComponent* QuestComp = Pawn ? Pawn->FindComponentByClass<UUWQuestComponent>() : nullptr;
	if (!QuestComp)
	{
		auto Json = MakeShared<FJsonObject>();
		Json->SetArrayField(TEXT("quests"), {});
		FString OutputString;
		auto Writer = TJsonWriterFactory<>::Create(&OutputString);
		FJsonSerializer::Serialize(Json, Writer);
		SendJsonResponse(OnComplete, 200, OutputString);
		return true;
	}

	TArray<TSharedPtr<FJsonValue>> QuestsArray;
	for (const FUWQuestInstance& QI : QuestComp->GetActiveQuests())
	{
		auto QJson = MakeShared<FJsonObject>();
		QJson->SetStringField(TEXT("name"), QI.Quest ? QI.Quest->GetName() : TEXT("Unknown"));

		static const TCHAR* QuestStateNames[] = {
			TEXT("NotStarted"), TEXT("Active"), TEXT("Completed"), TEXT("Failed"), TEXT("Abandoned")
		};
		int32 StateIdx = static_cast<int32>(QI.State);
		QJson->SetStringField(TEXT("state"),
			(StateIdx >= 0 && StateIdx < 5) ? QuestStateNames[StateIdx] : TEXT("Unknown"));

		TArray<TSharedPtr<FJsonValue>> ObjArray;
		for (const FUWObjectiveProgress& OP : QI.Objectives)
		{
			auto OJson = MakeShared<FJsonObject>();
			OJson->SetStringField(TEXT("id"), OP.ObjectiveID.ToString());
			OJson->SetNumberField(TEXT("current"), OP.CurrentCount);
			OJson->SetBoolField(TEXT("completed"), OP.bCompleted);
			OJson->SetBoolField(TEXT("failed"), OP.bFailed);
			ObjArray.Add(MakeShared<FJsonValueObject>(OJson));
		}
		QJson->SetArrayField(TEXT("objectives"), ObjArray);
		QuestsArray.Add(MakeShared<FJsonValueObject>(QJson));
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetArrayField(TEXT("quests"), QuestsArray);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

// ============================================================================
// Player Handlers
// ============================================================================

bool UUWEditorHttpServer::HandleGetPlayerStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	auto DataJson = MakeShared<FJsonObject>();

	// Location & rotation
	FVector Loc = Pawn->GetActorLocation();
	FRotator Rot = PC->GetControlRotation();

	auto LocJson = MakeShared<FJsonObject>();
	LocJson->SetNumberField(TEXT("x"), Loc.X);
	LocJson->SetNumberField(TEXT("y"), Loc.Y);
	LocJson->SetNumberField(TEXT("z"), Loc.Z);
	DataJson->SetObjectField(TEXT("location"), LocJson);

	auto RotJson = MakeShared<FJsonObject>();
	RotJson->SetNumberField(TEXT("pitch"), Rot.Pitch);
	RotJson->SetNumberField(TEXT("yaw"), Rot.Yaw);
	RotJson->SetNumberField(TEXT("roll"), Rot.Roll);
	DataJson->SetObjectField(TEXT("rotation"), RotJson);

	// Character-specific data
	AUWCharacter* Character = Cast<AUWCharacter>(Pawn);
	if (Character)
	{
		DataJson->SetNumberField(TEXT("health"), Character->GetHealth());
		DataJson->SetNumberField(TEXT("maxHealth"), Character->GetMetric(FName("Health")).MaxValue);
		DataJson->SetNumberField(TEXT("stamina"), Character->GetStamina());
		DataJson->SetNumberField(TEXT("maxStamina"), Character->GetMetric(FName("Stamina")).MaxValue);
		DataJson->SetBoolField(TEXT("isAlive"), Character->IsAlive());
	}
	else
	{
		DataJson->SetNumberField(TEXT("health"), -1);
		DataJson->SetNumberField(TEXT("maxHealth"), -1);
		DataJson->SetBoolField(TEXT("isAlive"), true);
	}

	// Move request tracking
	DataJson->SetStringField(TEXT("moveStatus"), ActiveMoveStatus);
	DataJson->SetNumberField(TEXT("moveRequestId"), ActiveMoveRequestId);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	Json->SetObjectField(TEXT("data"), DataJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandlePostPlayerMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FVector Target;
	FString ActorId;
	if (Body->TryGetStringField(TEXT("actorId"), ActorId) && !ActorId.IsEmpty())
	{
		// Find actor by name/label
		AActor* TargetActor = nullptr;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
			{
				TargetActor = *It;
				break;
			}
		}
		if (!TargetActor)
		{
			SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
			return true;
		}
		Target = TargetActor->GetActorLocation();
	}
	else
	{
		Target.X = Body->GetNumberField(TEXT("x"));
		Target.Y = Body->GetNumberField(TEXT("y"));
		Target.Z = Body->GetNumberField(TEXT("z"));
	}

	// Use SimpleMoveToLocation for NavMesh-based movement, fallback to teleport
	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetCurrent(World);
	if (NavSys && NavSys->GetDefaultNavDataInstance())
	{
		UAIBlueprintHelperLibrary::SimpleMoveToLocation(PC, Target);
	}
	else
	{
		// No NavMesh — teleport directly
		Pawn->SetActorLocation(Target);
	}

	int32 ReqId = NextMoveRequestId++;
	ActiveMoveRequestId = ReqId;
	ActiveMoveStatus = TEXT("in_progress");

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	auto DataJson = MakeShared<FJsonObject>();
	DataJson->SetNumberField(TEXT("requestId"), ReqId);
	Json->SetObjectField(TEXT("data"), DataJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);

	// Set up a timer to check movement completion
	FTimerHandle TimerHandle;
	World->GetTimerManager().SetTimer(TimerHandle, [this, ReqId]()
	{
		if (ActiveMoveRequestId == ReqId)
		{
			ActiveMoveStatus = TEXT("completed");
		}
	}, 0.5f, true);

	// Timeout after 30 seconds
	FTimerHandle TimeoutHandle;
	World->GetTimerManager().SetTimer(TimeoutHandle, [this, ReqId, TimerHandle, World]() mutable
	{
		if (ActiveMoveRequestId == ReqId && ActiveMoveStatus == TEXT("in_progress"))
		{
			ActiveMoveStatus = TEXT("timeout");
		}
		World->GetTimerManager().ClearTimer(TimerHandle);
	}, 30.0f, false);

	return true;
}

bool UUWEditorHttpServer::HandlePostPlayerLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!PC || !Pawn)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No player found"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FVector Target;
	FString ActorId;
	if (Body->TryGetStringField(TEXT("actorId"), ActorId) && !ActorId.IsEmpty())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
			{
				Target = It->GetActorLocation();
				break;
			}
		}
	}
	else
	{
		Target.X = Body->GetNumberField(TEXT("x"));
		Target.Y = Body->GetNumberField(TEXT("y"));
		Target.Z = Body->GetNumberField(TEXT("z"));
	}

	FRotator LookAtRot = (Target - Pawn->GetActorLocation()).Rotation();
	PC->SetControlRotation(LookAtRot);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	auto RotJson = MakeShared<FJsonObject>();
	RotJson->SetNumberField(TEXT("pitch"), LookAtRot.Pitch);
	RotJson->SetNumberField(TEXT("yaw"), LookAtRot.Yaw);
	RotJson->SetNumberField(TEXT("roll"), LookAtRot.Roll);
	Json->SetObjectField(TEXT("rotation"), RotJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandlePostPlayerInteract(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	AUWCharacter* Character = PC ? Cast<AUWCharacter>(PC->GetPawn()) : nullptr;
	if (!Character)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No UWCharacter found (may be in creator mode)"));
		return true;
	}

	bool bInteracted = Character->TryInteract();

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), bInteracted);
	if (!bInteracted)
	{
		Json->SetStringField(TEXT("error"), TEXT("No interactable in range"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, bInteracted ? 200 : 404, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandlePostPlayerUseAbility(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	AUWCharacter* Character = PC ? Cast<AUWCharacter>(PC->GetPawn()) : nullptr;
	if (!Character)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No UWCharacter found"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FString TagStr;
	if (!Body->TryGetStringField(TEXT("tag"), TagStr))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing 'tag' field"));
		return true;
	}

	UAbilitySystemComponent* ASC = Character->GetAbilitySystemComponent();
	if (!ASC)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No AbilitySystemComponent on character"));
		return true;
	}

	FGameplayTag AbilityTag = FGameplayTag::RequestGameplayTag(FName(*TagStr), false);
	if (!AbilityTag.IsValid())
	{
		SendErrorResponse(OnComplete, 400, FString::Printf(TEXT("Invalid gameplay tag: %s"), *TagStr));
		return true;
	}

	UUWAbilitySystemComponent* UWASC = Cast<UUWAbilitySystemComponent>(ASC);
	bool bActivated = UWASC ? UWASC->TryActivateAbilityByTag(AbilityTag) : false;

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), bActivated);
	if (!bActivated)
	{
		Json->SetStringField(TEXT("error"), TEXT("Failed to activate ability"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, bActivated ? 200 : 400, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandlePostPlayerUseItem(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No player pawn found"));
		return true;
	}

	UUWInventoryComponent* Inventory = Pawn->FindComponentByClass<UUWInventoryComponent>();
	if (!Inventory)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No inventory component on player"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FString ItemId;
	if (!Body->TryGetStringField(TEXT("itemId"), ItemId))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing 'itemId' field"));
		return true;
	}

	// Find item slot by matching item name
	int32 SlotIdx = -1;
	for (int32 i = 0; i < Inventory->GetSlots().Num(); ++i)
	{
		const FUWInventorySlot& Slot = Inventory->GetSlots()[i];
		if (!Slot.IsEmpty() && Slot.ItemStack.Item && Slot.ItemStack.Item->GetName() == ItemId)
		{
			SlotIdx = i;
			break;
		}
	}

	if (SlotIdx < 0)
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Item '%s' not found in inventory"), *ItemId));
		return true;
	}

	bool bUsed = Inventory->UseItem(SlotIdx);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), bUsed);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, bUsed ? 200 : 400, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandlePostPlayerAttack(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	APlayerController* PC = World->GetFirstPlayerController();
	AUWCharacter* Character = PC ? Cast<AUWCharacter>(PC->GetPawn()) : nullptr;
	if (!Character)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No UWCharacter found"));
		return true;
	}

	// Try to activate the attack ability via tag
	UUWAbilitySystemComponent* ASC = Cast<UUWAbilitySystemComponent>(Character->GetAbilitySystemComponent());
	if (!ASC)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No AbilitySystemComponent"));
		return true;
	}

	FGameplayTag AttackTag = FGameplayTag::RequestGameplayTag(FName("UW.Ability.Attack"), false);
	bool bActivated = AttackTag.IsValid() ? ASC->TryActivateAbilityByTag(AttackTag) : false;

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), bActivated);
	if (!bActivated)
	{
		Json->SetStringField(TEXT("error"), TEXT("No attack ability available"));
	}

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, bActivated ? 200 : 400, OutputString);
	return true;
}

// ============================================================================
// Observer Handlers
// ============================================================================

bool UUWEditorHttpServer::HandlePostObserverSpawn(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		SendErrorResponse(OnComplete, 503, TEXT("No world available"));
		return true;
	}

	// If already have an observer (or in creator mode with creator pawn), return it
	AUWCreatorPawn* Existing = GetOrFindObserverPawn();
	if (Existing)
	{
		auto Body = ParseRequestBody(Request);
		if (Body.IsValid())
		{
			const TSharedPtr<FJsonObject>* LocObj;
			if (Body->TryGetObjectField(TEXT("location"), LocObj))
			{
				FVector Loc(
					(*LocObj)->GetNumberField(TEXT("x")),
					(*LocObj)->GetNumberField(TEXT("y")),
					(*LocObj)->GetNumberField(TEXT("z"))
				);
				Existing->SetActorLocation(Loc);
			}
		}

		auto Json = MakeShared<FJsonObject>();
		Json->SetBoolField(TEXT("success"), true);
		Json->SetStringField(TEXT("observerId"), Existing->GetName());
		Json->SetBoolField(TEXT("spawned"), false);

		FString OutputString;
		auto Writer = TJsonWriterFactory<>::Create(&OutputString);
		FJsonSerializer::Serialize(Json, Writer);
		SendJsonResponse(OnComplete, 200, OutputString);
		return true;
	}

	// Parse spawn location
	FVector SpawnLoc(0.f, 0.f, 500.f);
	auto Body = ParseRequestBody(Request);
	if (Body.IsValid())
	{
		const TSharedPtr<FJsonObject>* LocObj;
		if (Body->TryGetObjectField(TEXT("location"), LocObj))
		{
			SpawnLoc.X = (*LocObj)->GetNumberField(TEXT("x"));
			SpawnLoc.Y = (*LocObj)->GetNumberField(TEXT("y"));
			SpawnLoc.Z = (*LocObj)->GetNumberField(TEXT("z"));
		}
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FRotator SpawnRot = FRotator::ZeroRotator;
	AUWCreatorPawn* NewPawn = World->SpawnActor<AUWCreatorPawn>(AUWCreatorPawn::StaticClass(), SpawnLoc, SpawnRot, SpawnParams);

	if (!NewPawn)
	{
		SendErrorResponse(OnComplete, 500, TEXT("Failed to spawn observer pawn"));
		return true;
	}

	ObserverPawn = NewPawn;

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	Json->SetStringField(TEXT("observerId"), NewPawn->GetName());
	Json->SetBoolField(TEXT("spawned"), true);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandlePostObserverMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWCreatorPawn* Observer = GetOrFindObserverPawn();
	if (!Observer)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No observer pawn. Call /api/observer/spawn first."));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FVector Target;
	FString ActorId;
	if (Body->TryGetStringField(TEXT("actorId"), ActorId) && !ActorId.IsEmpty())
	{
		UWorld* World = Observer->GetWorld();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
			{
				Target = It->GetActorLocation();
				break;
			}
		}
	}
	else
	{
		Target.X = Body->GetNumberField(TEXT("x"));
		Target.Y = Body->GetNumberField(TEXT("y"));
		Target.Z = Body->GetNumberField(TEXT("z"));
	}

	Observer->SetActorLocation(Target);

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	auto LocJson = MakeShared<FJsonObject>();
	LocJson->SetNumberField(TEXT("x"), Target.X);
	LocJson->SetNumberField(TEXT("y"), Target.Y);
	LocJson->SetNumberField(TEXT("z"), Target.Z);
	Json->SetObjectField(TEXT("location"), LocJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandlePostObserverLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWCreatorPawn* Observer = GetOrFindObserverPawn();
	if (!Observer)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No observer pawn"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FVector Target;
	FString ActorId;
	if (Body->TryGetStringField(TEXT("actorId"), ActorId) && !ActorId.IsEmpty())
	{
		UWorld* World = Observer->GetWorld();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
			{
				Target = It->GetActorLocation();
				break;
			}
		}
	}
	else
	{
		Target.X = Body->GetNumberField(TEXT("x"));
		Target.Y = Body->GetNumberField(TEXT("y"));
		Target.Z = Body->GetNumberField(TEXT("z"));
	}

	FRotator LookAtRot = (Target - Observer->GetActorLocation()).Rotation();

	// Set both actor rotation and controller rotation
	Observer->SetActorRotation(LookAtRot);
	AController* C = Observer->GetController();
	if (C)
	{
		C->SetControlRotation(LookAtRot);
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	auto RotJson = MakeShared<FJsonObject>();
	RotJson->SetNumberField(TEXT("pitch"), LookAtRot.Pitch);
	RotJson->SetNumberField(TEXT("yaw"), LookAtRot.Yaw);
	RotJson->SetNumberField(TEXT("roll"), LookAtRot.Roll);
	Json->SetObjectField(TEXT("rotation"), RotJson);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandlePostObserverOrbit(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWCreatorPawn* Observer = GetOrFindObserverPawn();
	if (!Observer)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No observer pawn"));
		return true;
	}

	auto Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	FString ActorId;
	if (!Body->TryGetStringField(TEXT("actorId"), ActorId))
	{
		SendErrorResponse(OnComplete, 400, TEXT("Missing 'actorId' field"));
		return true;
	}

	float Radius = 500.f;
	float Speed = 30.f;
	if (Body->HasField(TEXT("radius"))) Radius = Body->GetNumberField(TEXT("radius"));
	if (Body->HasField(TEXT("speed"))) Speed = Body->GetNumberField(TEXT("speed"));

	// Find target actor
	UWorld* World = Observer->GetWorld();
	AActor* TargetActor = nullptr;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetActorNameOrLabel() == ActorId || It->GetName() == ActorId)
		{
			TargetActor = *It;
			break;
		}
	}

	if (!TargetActor)
	{
		SendErrorResponse(OnComplete, 404, FString::Printf(TEXT("Actor '%s' not found"), *ActorId));
		return true;
	}

	// Position observer at orbit start point and look at target
	FVector Center = TargetActor->GetActorLocation();
	FVector OrbitPos = Center + FVector(Radius, 0.f, Radius * 0.5f);
	Observer->SetActorLocation(OrbitPos);

	FRotator LookRot = (Center - OrbitPos).Rotation();
	Observer->SetActorRotation(LookRot);
	if (AController* C = Observer->GetController())
	{
		C->SetControlRotation(LookRot);
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);
	Json->SetStringField(TEXT("info"), TEXT("Observer positioned at orbit start. Continuous orbit requires tick-based update."));

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandleGetObserverScreenshot(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	// Screenshot capture is async in UE — the HTTP handler runs on game thread,
	// so we request a screenshot and return the path. The caller must poll or wait.
	SendErrorResponse(OnComplete, 501,
		TEXT("Screenshot capture requires async pipeline. Use unreal-remote MCP editor_take_screenshot instead."));
	return true;
}

bool UUWEditorHttpServer::HandleGetObserverStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	AUWCreatorPawn* Observer = GetOrFindObserverPawn();
	if (!Observer)
	{
		SendErrorResponse(OnComplete, 404, TEXT("No observer pawn"));
		return true;
	}

	FVector Loc = Observer->GetActorLocation();
	FRotator Rot = Observer->GetActorRotation();
	if (AController* C = Observer->GetController())
	{
		Rot = C->GetControlRotation();
	}

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);

	auto LocJson = MakeShared<FJsonObject>();
	LocJson->SetNumberField(TEXT("x"), Loc.X);
	LocJson->SetNumberField(TEXT("y"), Loc.Y);
	LocJson->SetNumberField(TEXT("z"), Loc.Z);
	Json->SetObjectField(TEXT("location"), LocJson);

	auto RotJson = MakeShared<FJsonObject>();
	RotJson->SetNumberField(TEXT("pitch"), Rot.Pitch);
	RotJson->SetNumberField(TEXT("yaw"), Rot.Yaw);
	RotJson->SetNumberField(TEXT("roll"), Rot.Roll);
	Json->SetObjectField(TEXT("rotation"), RotJson);

	Json->SetStringField(TEXT("pawnClass"), Observer->GetClass()->GetName());

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

bool UUWEditorHttpServer::HandleDeleteObserver(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!ObserverPawn.IsValid())
	{
		// Don't destroy the default creator pawn
		SendErrorResponse(OnComplete, 404, TEXT("No spawned observer to destroy (default creator pawn is not destroyable via API)"));
		return true;
	}

	ObserverPawn->Destroy();
	ObserverPawn.Reset();

	auto Json = MakeShared<FJsonObject>();
	Json->SetBoolField(TEXT("success"), true);

	FString OutputString;
	auto Writer = TJsonWriterFactory<>::Create(&OutputString);
	FJsonSerializer::Serialize(Json, Writer);
	SendJsonResponse(OnComplete, 200, OutputString);
	return true;
}

// ============================================================================
// Vision Taxonomy Handlers
// ============================================================================

// Lazily created per-server-instance, lives as long as the subsystem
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

bool UUWEditorHttpServer::HandlePostTaxonomyVisionClassify(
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

	UUWAssetTaxonomy* Taxonomy = GetGameInstance()->GetSubsystem<UUWAssetTaxonomy>();
	UUWRemoteVisionClassifier* Vision = GetOrCreateVisionClassifier(this);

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
	auto ResponseCallback = [OnComplete, this](const FUWVisionClassifyResult& Result, UStaticMesh* /*Mesh*/)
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
		// Mesh path: render thumbnail → send to backend
		Vision->RequestClassificationWithCallback(Mesh, Taxonomy, ResponseCallback);
	}
	return true;
}

bool UUWEditorHttpServer::HandleGetTaxonomyVisionHealth(
	const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWRemoteVisionClassifier* Vision = GetOrCreateVisionClassifier(this);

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

bool UUWEditorHttpServer::HandleGetTaxonomyVisionSettings(
	const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	UUWRemoteVisionClassifier* Vision = GetOrCreateVisionClassifier(this);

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

bool UUWEditorHttpServer::HandlePostTaxonomyVisionSettings(
	const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	TSharedPtr<FJsonObject> Body = ParseRequestBody(Request);
	if (!Body.IsValid())
	{
		SendErrorResponse(OnComplete, 400, TEXT("Invalid JSON body"));
		return true;
	}

	UUWRemoteVisionClassifier* Vision = GetOrCreateVisionClassifier(this);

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
