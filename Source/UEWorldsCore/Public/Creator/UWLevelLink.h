// UWLevelLink.h
#pragma once

#include "CoreMinimal.h"
#include "UWLevelLink.generated.h"

/**
 * Defines a link between two levels for seamless streaming transitions.
 * Stored in FUWWorldDocument to persist level connections.
 */
USTRUCT(BlueprintType)
struct UEWORLDSCORE_API FUWLevelLink
{
	GENERATED_BODY()

	/** Unique ID of this link (for bidirectional matching) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level Link")
	FName LinkId;

	/** World/level ID of the target level (worlds-service slug or PAK ID) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level Link")
	FString TargetWorldId;

	/** Link ID in the target level that connects back to this one (for bidirectional) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level Link")
	FName TargetLinkId;

	/** Distance at which to begin preloading the target level's PAK (in UU) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level Link", meta = (ClampMin = "1000.0"))
	float PreloadDistance = 5000.0f;

	/** Distance at which to actually stream-load the target level (in UU) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level Link", meta = (ClampMin = "500.0"))
	float StreamDistance = 1500.0f;

	/** Seconds to keep the target level in memory after player exits the zone */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level Link", meta = (ClampMin = "0.0"))
	float UnloadDelay = 30.0f;

	/** Spawn transform offset in the target level (where player appears) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Level Link")
	FTransform TargetSpawnTransform;
};
