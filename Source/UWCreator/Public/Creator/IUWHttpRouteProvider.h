// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "HttpPath.h"
#include "HttpServerRequest.h"
#include "HttpResultCallback.h"
#include "HttpRequestHandler.h"
#include "HttpRouteHandle.h"

/**
 * Interface for plugins/GameFeatures to register HTTP routes on UWEditorHttpServer.
 * Implement this interface, return route definitions, and call
 * UUWEditorHttpServer::RegisterRouteProvider(this) to bind your routes.
 *
 * Conflict detection is path-level (not path+verb). A provider cannot register
 * a new verb on an existing path — this prevents accidental route shadowing.
 */
class UWCREATOR_API IUWHttpRouteProvider
{
public:
	virtual ~IUWHttpRouteProvider() = default;

	struct FRouteDefinition
	{
		FString Path;
		EHttpServerRequestVerbs Verbs;
		FHttpRequestHandler Handler;
	};

	/** Return all route definitions this provider wants to register. */
	virtual TArray<FRouteDefinition> GetRouteDefinitions() const = 0;
};
