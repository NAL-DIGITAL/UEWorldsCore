// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryGenerator.h"
#include "GameplayTagContainer.h"
#include "UWAffordanceEnvQuery.generated.h"

class UEnvQueryContext;

/**
 * UUWAffordanceEnvQuery — EQS generator that finds actors matching UW affordance tags.
 *
 * Searches for actors in a radius around the querier that implement
 * IGameplayTagAssetInterface and possess ALL of the RequiredAffordances tags.
 * Useful for AI goal planning: "find something I can sit on", "find usable objects".
 *
 * Works with RPAI via URpaiActionTask_EnvQuery — set this as the QueryTemplate's
 * generator to have RPAI goals seek out affordance-tagged objects.
 *
 * Common affordance tags:
 *   UW.Affordance.Sit, UW.Affordance.Use, UW.Affordance.Open,
 *   UW.Affordance.Pickup, UW.Affordance.Interact, UW.Affordance.Hide
 */
UCLASS(meta = (DisplayName = "UW Affordance Tags"))
class UWAI_API UUWAffordanceEnvQuery : public UEnvQueryGenerator
{
	GENERATED_BODY()

public:
	UUWAffordanceEnvQuery();

	/** Affordance tags that target actors must have (ALL required) */
	UPROPERTY(EditDefaultsOnly, Category = "Generator")
	FGameplayTagContainer RequiredAffordances;

	/** Optional: exclude actors with any of these tags */
	UPROPERTY(EditDefaultsOnly, Category = "Generator")
	FGameplayTagContainer ExcludedTags;

	/** Search radius around the querier (world units) */
	UPROPERTY(EditDefaultsOnly, Category = "Generator", meta = (ClampMin = "100.0"))
	float SearchRadius = 2000.0f;

	/** Context for the search center (defaults to querier) */
	UPROPERTY(EditDefaultsOnly, Category = "Generator")
	TSubclassOf<UEnvQueryContext> SearchCenter;

	virtual void GenerateItems(FEnvQueryInstance& QueryInstance) const override;

	virtual FText GetDescriptionTitle() const override;
	virtual FText GetDescriptionDetails() const override;
};
