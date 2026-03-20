// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Creator/UWWorldFormat.h"
#include "UWProgressiveLoader.generated.h"

/**
 * Progressive world loader — spawns actors in distance-based priority bands
 * to avoid frame hitches on large worlds.
 *
 * Band 0 (immediate):  < 30m from spawn  → spawned synchronously in BeginLoad
 * Band 1 (near):       30-100m           → 10 actors/frame
 * Band 2 (medium):     100-300m          → 5 actors/frame
 * Band 3 (distant):    > 300m            → 2 actors/frame
 *
 * Usage:
 *   Loader->BeginLoad(World, Document);   // Band 0 spawned immediately
 *   while (!Loader->TickLoading()) { }    // Call each frame
 */
UCLASS()
class UWCREATOR_API UUWProgressiveLoader : public UObject
{
	GENERATED_BODY()

public:
	/** Begin progressive loading. Spawns Band 0 immediately, returns control to caller.
	 *  Call TickLoading() each frame to continue. */
	void BeginLoad(UWorld* World, const FUWWorldDocument& Document);

	/** Spawn next batch of actors. Returns true when ALL actors are spawned and connections finalized. */
	bool TickLoading();

	/** How many actors remain to be spawned */
	UFUNCTION(BlueprintPure, Category = "UW Creator|Progressive")
	int32 GetRemainingCount() const;

	/** Progress from 0.0 (nothing spawned) to 1.0 (all done) */
	UFUNCTION(BlueprintPure, Category = "UW Creator|Progressive")
	float GetProgress() const;

	/** True while loading is in progress */
	UFUNCTION(BlueprintPure, Category = "UW Creator|Progressive")
	bool IsLoading() const { return bIsLoading; }

	/** Get the map of ActorID -> spawned actor (for connection resolution) */
	const TMap<FString, AActor*>& GetSpawnedActors() const { return SpawnedActors; }

	// --- Delegates ---

	DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBandComplete, int32, BandIndex);

	/** Fired when all actors in a priority band have been spawned */
	UPROPERTY(BlueprintAssignable, Category = "UW Creator|Progressive")
	FOnBandComplete OnBandComplete;

	DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnLoadComplete);

	/** Fired when all actors are spawned and connections are finalized */
	UPROPERTY(BlueprintAssignable, Category = "UW Creator|Progressive")
	FOnLoadComplete OnLoadComplete;

	/** Native delegate for each actor spawned (subsystem binds to this for registration) */
	DECLARE_DELEGATE_TwoParams(FOnActorSpawnedNative, const FString& /*ActorID*/, AActor* /*Actor*/);
	FOnActorSpawnedNative OnActorSpawnedNative;

	// --- Band Configuration ---

	/** Band thresholds in UE units (1uu = 1cm) */
	static constexpr float Band0Radius = 3000.f;   // 30m
	static constexpr float Band1Radius = 10000.f;  // 100m
	static constexpr float Band2Radius = 30000.f;  // 300m

	/** Max actors to spawn per frame for each band */
	static constexpr int32 Band1ActorsPerFrame = 10;
	static constexpr int32 Band2ActorsPerFrame = 5;
	static constexpr int32 Band3ActorsPerFrame = 2;

	/** Classify a SpawnPriority value into a band index (0-3) */
	static int32 GetBandForPriority(float Priority);

private:
	UPROPERTY()
	TObjectPtr<UWorld> TargetWorld;

	FUWWorldDocument PendingDocument;
	TMap<FString, AActor*> SpawnedActors;
	int32 CurrentIndex = 0;
	int32 TotalActors = 0;
	bool bIsLoading = false;
	int32 LastBroadcastBand = -1;

	static int32 GetActorsPerFrameForBand(int32 Band);
	AActor* SpawnActorFromRecord(const FUWActorRecord& Record);
	void ComputeSpawnPriorities();
	void FinalizeConnections();
	void FinalizeParentAttachments();
};
