// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HttpServerModule.h"
#include "HttpPath.h"
#include "HttpServerRequest.h"
#include "HttpResultCallback.h"
#include "HttpServerResponse.h"
#include "Creator/UWWorldFormat.h"
#include "Creator/IUWHttpRouteProvider.h"
#include "UWEditorHttpServer.generated.h"

class UUWCreatorSubsystem;
class IHttpRouter;
class FJsonObject;
class AUWCreatorPawn;

/**
 * Embedded HTTP server for AI agent <-> UE communication.
 * Runs on localhost:8080 (configurable) during creator mode.
 *
 * Endpoints:
 *   GET  /api/schema          - Full JSON schema of all spawnable classes
 *   GET  /api/catalog         - Brief class catalog
 *   GET  /api/world           - Current world document as JSON
 *   POST /api/world           - Replace entire world from JSON
 *   POST /api/actors          - Spawn actor (body: FUWActorRecord as JSON)
 *   DELETE /api/actors/{id}   - Delete actor by ID
 *   PATCH /api/actors/{id}    - Update actor properties/transform
 *   GET  /api/actors/{id}     - Get single actor details
 *   POST /api/connect         - Connect two primitives
 *   POST /api/undo            - Undo last command
 *   POST /api/redo            - Redo last undone command
 *   GET  /api/history         - Command history summary
 *   POST /api/batch           - Execute batch of commands
 *
 *   GET  /api/taxonomy/classify    - Classify a mesh, return tags + recommended class
 *   POST /api/taxonomy/wrap        - Auto-wrap a mesh into an actor
 *   GET  /api/taxonomy/rules       - List all taxonomy rules
 *   POST /api/taxonomy/rules       - Register a new rule at runtime
 *   GET  /api/taxonomy/mappings    - List tag-to-property mappings
 */
UCLASS()
class UWCREATOR_API UUWEditorHttpServer : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Server")
	void StartServer(int32 Port = 8090);

	UFUNCTION(BlueprintCallable, Category = "UW Creator|Server")
	void StopServer();

	UFUNCTION(BlueprintPure, Category = "UW Creator|Server")
	bool IsRunning() const { return bIsRunning; }

	UFUNCTION(BlueprintPure, Category = "UW Creator|Server")
	int32 GetPort() const { return ServerPort; }

	/** Register an external route provider. Returns false if any route path conflicts. */
	bool RegisterRouteProvider(IUWHttpRouteProvider* Provider);

	/** Unregister a provider and unbind all its routes. */
	void UnregisterRouteProvider(IUWHttpRouteProvider* Provider);

private:
	bool bIsRunning = false;
	int32 ServerPort = 8090;
	TSharedPtr<IHttpRouter> HttpRouter;

	/** Handles for built-in routes — used for clean unbinding in StopServer. */
	TArray<FHttpRouteHandle> BuiltinRouteHandles;

	/** Manually spawned observer pawn (separate from creator mode default pawn). */
	TWeakObjectPtr<AUWCreatorPawn> ObserverPawn;

	/** Move request tracking for player moveTo polling. */
	int32 NextMoveRequestId = 1;
	int32 ActiveMoveRequestId = 0;
	FString ActiveMoveStatus = TEXT("idle");

	// ===== Response Caching =====
	FString CachedWorldJson;
	bool bWorldCacheDirty = true;

	FString CachedSchemaJson;
	bool bSchemaCacheDirty = true;

	/** Called when the world changes — matches FUWWorldChangedDelegate signature */
	UFUNCTION()
	void OnWorldChangedHandler(const FString& ChangeDescription) { bWorldCacheDirty = true; }

	void InvalidateWorldCache() { bWorldCacheDirty = true; }
	void InvalidateSchemaCache() { bSchemaCacheDirty = true; }

	const FString& GetCachedWorldJson();
	const FString& GetCachedSchemaJson();

	// Route handlers
	bool HandleGetSchema(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetCatalog(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetWorld(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostWorld(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleDeleteActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePatchActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetActor(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostConnect(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostUndo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostRedo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetHistory(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostBatch(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Taxonomy route handlers
	bool HandleGetTaxonomyClassify(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostTaxonomyWrap(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetTaxonomyRules(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostTaxonomyRules(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetTaxonomyMappings(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Vision taxonomy handlers
	bool HandlePostTaxonomyVisionClassify(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetTaxonomyVisionHealth(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetTaxonomyVisionSettings(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostTaxonomyVisionSettings(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Game state handlers
	bool HandleGetGameState(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetGameMode(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostGameSetMode(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetGameScores(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetGameQuests(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Player handlers
	bool HandleGetPlayerStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerInteract(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerUseAbility(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerUseItem(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostPlayerAttack(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	// Observer handlers
	bool HandlePostObserverSpawn(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostObserverMoveTo(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostObserverLookAt(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandlePostObserverOrbit(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetObserverScreenshot(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleGetObserverStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleDeleteObserver(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

	/** Helper: get observer pawn (explicitly spawned, or fallback to creator pawn). */
	AUWCreatorPawn* GetOrFindObserverPawn() const;

	static void SendJsonResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Json);
	static void SendErrorResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Message);

	/** Extract the actor ID from a URL path like /api/actors/Actor_0 */
	static FString ExtractActorIDFromPath(const FString& RelativePath);

	/** Parse request body bytes into a JSON object */
	static TSharedPtr<FJsonObject> ParseRequestBody(const FHttpServerRequest& Request);

	/** Parse a property value from a JSON value + type hint */
	static FUWPropertyValue JsonToPropertyValue(const TSharedPtr<FJsonObject>& PropObj);

	UUWCreatorSubsystem* GetCreator() const;

	/** Registered path strings for conflict detection. */
	TSet<FString> RegisteredPaths;

	/** Map provider → {route handles, registered paths} for cleanup. */
	struct FProviderRegistration
	{
		TArray<FHttpRouteHandle> Handles;
		TArray<FString> Paths;
	};
	TMap<IUWHttpRouteProvider*, FProviderRegistration> ProviderRegistrations;
};
