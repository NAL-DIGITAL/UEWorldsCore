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

/**
 * Embedded HTTP server for AI agent <-> UE communication.
 * Runs on localhost:8090 (configurable) during creator mode.
 *
 * Core endpoints (built-in):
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
 * Additional routes registered via IUWHttpRouteProvider:
 *   Game state, player, observer routes  -> UWGameplay::FUWGameStateRouteProvider
 *   Taxonomy, vision routes              -> UWTaxonomy::FUWTaxonomyRouteProvider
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

	/** Get the auth token (for external tools that need programmatic access). */
	UFUNCTION(BlueprintPure, Category = "UW Creator|Server")
	FString GetAuthToken() const { return AuthToken; }

	/**
	 * Validate an incoming request (auth + rate limit).
	 * Route providers should call this at the start of every handler.
	 * Returns true if the request is authorized and within rate limits.
	 * If false, an error response has already been sent — the handler should return true immediately.
	 * OPTIONS preflight requests are handled automatically (sends CORS headers, returns false).
	 */
	bool ValidateRequest(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);

private:
	bool bIsRunning = false;
	int32 ServerPort = 8090;
	TSharedPtr<IHttpRouter> HttpRouter;

	// ===== Authentication =====

	/** Bearer token generated on StartServer(). Callers must send Authorization: Bearer <token>. */
	FString AuthToken;

	/** Allowed CORS origin. Defaults to http://localhost. Configurable via CVar. */
	FString AllowedOrigin;

	/** Validate Authorization: Bearer <token> header. Returns true if valid. */
	bool ValidateAuth(const FHttpServerRequest& Request) const;

	/**
	 * Returns true only if the request originated from the loopback interface
	 * (127.0.0.0/8 or ::1, including IPv4-mapped IPv6 loopback). UE's HTTP server
	 * binds to all interfaces (0.0.0.0), so this is the primary network-level
	 * boundary that keeps the world-management API off the LAN.
	 * Fail-safe: a missing / invalid / unparseable PeerAddress is treated as NON-loopback.
	 */
	static bool IsLoopbackRequest(const FHttpServerRequest& Request);

	/**
	 * Constant-time string comparison. Examines every byte of the longer input
	 * regardless of where the first mismatch occurs, so comparison time does not
	 * leak how many leading characters of the secret were guessed correctly.
	 */
	static bool ConstantTimeEquals(const FString& A, const FString& B);

	/** Send a CORS preflight (OPTIONS) response with no auth required. */
	void SendCorsPreflightResponse(const FHttpResultCallback& OnComplete);

	// ===== Rate Limiting =====

	/** Per-IP request counts for the current window. */
	TMap<FString, int32> RequestCounts;

	/** Platform time (seconds) when the rate limit window started. */
	double RateLimitWindowStart = 0.0;

	/** Max requests per IP per second. */
	static constexpr int32 MaxRequestsPerSecond = 100;

	/** Check rate limit for the given request. Returns true if within limit. */
	bool CheckRateLimit(const FHttpServerRequest& Request);

	/** Extract client IP string from request PeerAddress. */
	static FString GetClientIP(const FHttpServerRequest& Request);

	/** Extract the bearer token presented by the client, empty if absent / malformed. */
	static FString ExtractBearerToken(const FHttpServerRequest& Request);

	/** Handles for built-in routes — used for clean unbinding in StopServer. */
	TArray<FHttpRouteHandle> BuiltinRouteHandles;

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

	// Taxonomy routes moved to UWTaxonomy/Routes/UWTaxonomyRouteProvider
	// Game state, player, observer routes moved to UWGameplay/Routes/UWGameStateRouteProvider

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
