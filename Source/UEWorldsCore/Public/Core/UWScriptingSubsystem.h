// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWScriptingSubsystem.generated.h"

/** Delegate broadcast when a script reports progress (for AI Editor streaming UI). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnScriptProgress, const FString&, Message);

/**
 * Scripting subsystem — the API layer for Lua/UnLua modding.
 *
 * This subsystem exposes safe, sandboxed functions that user scripts can call.
 * UnLua automatically binds any UFUNCTION to Lua. This class is the curated
 * API surface — only functions here are intended for modders.
 *
 * Security model:
 * - No file system access
 * - No network access
 * - No engine internals
 * - Only gameplay-level operations
 *
 * Usage from Lua:
 *   local scripting = UE.UUWScriptingSubsystem.Get()
 *   scripting:SpawnPrimitive("/Script/UWObjects.UWSwitch", FVector(100,0,50))
 *   scripting:ConnectPrimitives("Switch_1", "Door_1")
 *   scripting:SendSignal("Switch_1", "Activated")
 */
UCLASS()
class UEWORLDSCORE_API UUWScriptingSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// ========== World Manipulation ==========

	/** Spawn a primitive actor by class path */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|World")
	AActor* SpawnPrimitive(const FString& ClassPath, FVector Location, FRotator Rotation = FRotator::ZeroRotator);

	/** Delete an actor by ID */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|World")
	bool DestroyActorByID(const FString& ActorID);

	/** Move an actor to a new location */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|World")
	bool SetActorLocation(const FString& ActorID, FVector NewLocation);

	/** Get actor location by ID */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|World")
	FVector GetActorLocation(const FString& ActorID) const;

	// ========== Signal System ==========

	/** Connect two primitives (source sends signals to target) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Signals")
	bool ConnectPrimitives(const FString& SourceID, const FString& TargetID);

	/** Disconnect two primitives */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Signals")
	bool DisconnectPrimitives(const FString& SourceID, const FString& TargetID);

	/** Send a signal to a primitive */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Signals")
	bool SendSignal(const FString& TargetID, FName SignalName, float Value = 0.0f);

	// ========== Game State ==========

	/** Get current game mode name */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Game")
	FString GetGameModeName() const;

	/** Get player count */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Game")
	int32 GetPlayerCount() const;

	/** Get a game variable (shared state) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Game")
	float GetGameVariable(FName Key, float DefaultValue = 0.0f) const;

	/** Set a game variable */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Game")
	void SetGameVariable(FName Key, float Value);

	// ========== Player ==========

	/** Get local player's health (0-1) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Player")
	float GetPlayerHealthPercent() const;

	/** Get local player's location */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Player")
	FVector GetPlayerLocation() const;

	/** Give currency to the local player */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Player")
	bool GivePlayerCurrency(FName CurrencyID, int64 Amount);

	// ========== Messaging ==========

	/** Broadcast a gameplay message on a channel tag */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Messages")
	void BroadcastMessage(FGameplayTag Channel, const FString& Payload);

	/** Log a message (visible in output log, safe for modders) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Debug")
	static void ScriptLog(const FString& Message);

	/** Log a warning */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Debug")
	static void ScriptWarning(const FString& Message);

	// ========== Utilities ==========

	/** Get world time in seconds */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Util")
	float GetWorldTime() const;

	/** Get a random float in range */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Util")
	static float RandomFloat(float Min, float Max);

	/** Get a random integer in range */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Util")
	static int32 RandomInt(int32 Min, int32 Max);

	/** Delay execution (queues a deferred task) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Util")
	void DelayedCall(float Seconds, const FString& CallbackName);

	// ========== Actor Transforms (NEW — for AI Editor Lua) ==========

	/** Set actor rotation */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|World")
	bool SetActorRotation(const FString& ActorID, FRotator NewRotation);

	/** Get actor rotation */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|World")
	FRotator GetActorRotation(const FString& ActorID) const;

	/** Set actor scale */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|World")
	bool SetActorScale(const FString& ActorID, FVector NewScale);

	/** Set a property on an actor (string value, uses UE reflection) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|World")
	bool SetActorProperty(const FString& ActorID, FName PropertyName, const FString& Value);

	/** Get a property from an actor as string (uses UE reflection) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|World")
	FString GetActorProperty(const FString& ActorID, FName PropertyName) const;

	// ========== Actor Queries (NEW) ==========

	/** Get all actor IDs in the world (optionally filtered by class) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Query")
	TArray<FString> GetAllActorIDs(const FString& ClassFilter = TEXT("")) const;

	/** Get actor IDs within radius of a point */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Query")
	TArray<FString> GetActorsInRadius(FVector Center, float Radius) const;

	/** Find an actor by name substring */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Query")
	FString FindActorByName(const FString& NameSubstring) const;

	/** Get actor class path */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Query")
	FString GetActorClass(const FString& ActorID) const;

	// ========== Undo/Redo (NEW) ==========

	/** Undo last action */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|History")
	bool Undo();

	/** Redo last undone action */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|History")
	bool Redo();

	// ========== Scene Context (NEW) ==========

	/** Get camera location */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Context")
	FVector GetCameraLocation() const;

	/** Get camera rotation */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Context")
	FRotator GetCameraRotation() const;

	// ========== Game Mode (NEW) ==========

	/** Set game mode for next map load */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Game")
	bool SetGameMode(const FString& GameModeClass);

	// ========== Progress Reporting (NEW — for AI Editor streaming) ==========

	/** Report progress message (sent to AI Editor UI via delegate) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Progress")
	void ReportProgress(const FString& Message);

	/** Delegate broadcast when a Lua script reports progress. Bind from AI Editor UI. */
	UPROPERTY(BlueprintAssignable, Category = "UW|Scripting|Progress")
	FOnScriptProgress OnProgress;

	// ========== Asset Discovery (NEW — AI Editor context) ==========

	/** Get all spawnable class paths (UWPrimitive subclasses + common actor types) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Assets")
	TArray<FString> GetSpawnableClasses() const;

	/** Get property names and types for a class (schema for AI Editor) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Assets")
	TMap<FString, FString> GetClassProperties(const FString& ClassPath) const;

	/** Search content for assets by name substring (meshes, materials, blueprints) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Assets")
	TArray<FString> FindAssets(const FString& SearchQuery, int32 MaxResults = 20) const;

	/** Get the pending game mode class path (set by SetGameMode, consumed on next map load) */
	UFUNCTION(BlueprintPure, Category = "UW|Scripting|Game")
	FString GetPendingGameModeClass() const { return PendingGameModeClass; }

	/** Clear the pending game mode override (called after consuming it on map load) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Game")
	void ClearPendingGameMode() { PendingGameModeClass.Empty(); }

	/** Clear the actor ID cache (call on level transitions or major world changes) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Cache")
	void ClearActorCache();

	/** Invalidate the spawnable class cache (forces re-scan on next GetSpawnableClasses call) */
	UFUNCTION(BlueprintCallable, Category = "UW|Scripting|Cache")
	void InvalidateSpawnableCache();

private:
	/** Script-accessible game variables */
	TMap<FName, float> ScriptVariables;

	/** Game mode class path queued for next map load via SetGameMode().
	 *  Consumed by GameInstance or Creator subsystem during ServerTravel/OpenLevel.
	 *  Cleared after use via ClearPendingGameMode(). */
	FString PendingGameModeClass;

	/** Find actor by ID string. Uses ActorIDCache for O(1) lookup, falls back to TActorIterator on cache miss. */
	AActor* FindActorByID(const FString& ActorID) const;

	// ========== Caches ==========

	/** Cached actor lookup by FName. Mutable because FindActorByID is const but updates cache on miss. */
	mutable TMap<FName, TWeakObjectPtr<AActor>> ActorIDCache;

	/** Cached class lookups by class path string. Avoids repeat synchronous LoadClass calls.
	 *  Cleared on level change via ClearActorCache(). */
	TMap<FString, UClass*> ClassPathCache;

	/** Cached list of spawnable class paths */
	mutable TArray<FString> CachedSpawnableClasses;

	/** Whether the spawnable class cache is populated */
	mutable bool bSpawnableCacheValid = false;
};
