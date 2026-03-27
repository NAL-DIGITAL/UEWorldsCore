// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creator/IUWHttpRouteProvider.h"

/**
 * HTTP route provider for taxonomy classification, auto-wrapping,
 * rules management, and vision-based classification.
 * Registers with UUWEditorHttpServer via the IUWHttpRouteProvider interface.
 *
 * Routes provided:
 *   GET  /api/taxonomy/classify          - Classify mesh by name/geometry
 *   POST /api/taxonomy/wrap              - Auto-wrap mesh into tagged actor
 *   GET  /api/taxonomy/rules             - List all taxonomy rules
 *   POST /api/taxonomy/rules             - Register a new rule at runtime
 *   GET  /api/taxonomy/mappings          - List tag-to-property mappings
 *
 *   POST /api/taxonomy/vision/classify   - Vision-based classification (Florence-2, Molmo2)
 *   GET  /api/taxonomy/vision/health     - Vision backend health check
 *   GET  /api/taxonomy/vision/settings   - Current vision settings
 *   POST /api/taxonomy/vision/settings   - Update vision settings
 */
class UWTAXONOMY_API FUWTaxonomyRouteProvider : public IUWHttpRouteProvider
{
public:
	FUWTaxonomyRouteProvider();
	~FUWTaxonomyRouteProvider();

	//~ IUWHttpRouteProvider interface
	virtual TArray<FRouteDefinition> GetRouteDefinitions() const override;

	/** Must be called before registering so handlers can access the game instance. */
	void SetGameInstance(UGameInstance* InGameInstance) { GameInstance = InGameInstance; }

private:
	// Core taxonomy handlers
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

	// Utility
	static void SendJsonResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Json);
	static void SendErrorResponse(const FHttpResultCallback& OnComplete, int32 StatusCode, const FString& Message);
	static TSharedPtr<FJsonObject> ParseRequestBody(const FHttpServerRequest& Request);

	TWeakObjectPtr<UGameInstance> GameInstance;
};
