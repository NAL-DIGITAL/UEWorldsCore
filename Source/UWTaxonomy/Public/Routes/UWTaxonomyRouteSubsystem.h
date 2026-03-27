// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWTaxonomyRouteSubsystem.generated.h"

class FUWTaxonomyRouteProvider;

/**
 * Lightweight subsystem that creates and registers the FUWTaxonomyRouteProvider
 * with UUWEditorHttpServer on initialization. This ensures taxonomy and vision
 * classification HTTP routes are available whenever the HTTP server is running.
 */
UCLASS()
class UWTAXONOMY_API UUWTaxonomyRouteSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override { return true; }

private:
	TUniquePtr<FUWTaxonomyRouteProvider> RouteProvider;
};
