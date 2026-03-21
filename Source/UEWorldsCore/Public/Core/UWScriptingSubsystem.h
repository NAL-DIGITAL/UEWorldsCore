// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameplayTagContainer.h"
#include "UWScriptingSubsystem.generated.h"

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

private:
	/** Script-accessible game variables */
	TMap<FName, float> ScriptVariables;

	/** Find actor by ID string (searches world) */
	AActor* FindActorByID(const FString& ActorID) const;
};
