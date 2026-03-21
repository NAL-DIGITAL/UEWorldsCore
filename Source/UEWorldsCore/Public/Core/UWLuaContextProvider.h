// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWLuaContextProvider.generated.h"

/**
 * Pre-collects world context for AI Editor / LLM sessions via Lua scripts.
 *
 * Instead of the LLM spending tokens on discovery calls each turn,
 * this subsystem runs default context scripts on session start and
 * returns a formatted context string ready to inject into the LLM prompt.
 *
 * Context includes:
 * - Scene overview (actor count by class, map name, game mode)
 * - Nearby actors with properties (within camera radius)
 * - Available spawnable classes with key properties
 * - Signal connections between primitives
 * - Camera position and look direction
 * - Quick reference of uw.* API
 *
 * Usage:
 *   UUWLuaContextProvider* Ctx = GI->GetSubsystem<UUWLuaContextProvider>();
 *   FString Context = Ctx->CollectFullContext();
 *   // Inject into LLM system prompt
 */
UCLASS()
class UEWORLDSCORE_API UUWLuaContextProvider : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/**
	 * Collect full context as formatted string for LLM prompt injection.
	 * Runs all default context scripts and assembles the result.
	 * Typically ~2-5KB of text depending on scene complexity.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW|Context")
	FString CollectFullContext() const;

	/** Collect only scene overview (actors, map, mode) */
	UFUNCTION(BlueprintCallable, Category = "UW|Context")
	FString CollectSceneOverview() const;

	/** Collect nearby actors with details */
	UFUNCTION(BlueprintCallable, Category = "UW|Context")
	FString CollectNearbyActors(float Radius = 5000.0f, int32 MaxActors = 30) const;

	/** Collect available classes for spawning */
	UFUNCTION(BlueprintCallable, Category = "UW|Context")
	FString CollectAvailableClasses() const;

	/** Collect signal connections between primitives */
	UFUNCTION(BlueprintCallable, Category = "UW|Context")
	FString CollectConnections() const;

	/** Collect compact API reference */
	UFUNCTION(BlueprintCallable, Category = "UW|Context")
	static FString GetAPIReference();

	/** Max nearby actors to include in context */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Context")
	int32 DefaultMaxNearbyActors = 30;

	/** Radius for nearby actor search */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW|Context")
	float DefaultNearbyRadius = 5000.0f;
};
