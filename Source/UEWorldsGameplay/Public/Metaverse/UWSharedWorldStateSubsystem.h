// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UWSharedWorldTypes.h"
#include "UWSharedWorldStateSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSharedStateUpdated, const FName&, MetricName);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWConnectionStateChanged, EUWSharedConnectionState, NewState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSharedActorsUpdated, const TArray<FUWSharedActorState>&, UpdatedActors);

/**
 * Shared world state subsystem - foundation for multi-instance live event coordination.
 * Manages shared actor state and aggregate metrics across multiple game instances.
 * Override SendToCoordinationServer in a subclass to provide actual transport.
 */
UCLASS()
class UEWORLDSGAMEPLAY_API UUWSharedWorldStateSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// --- Connection ---

	/** Connect to shared state for a live event */
	UFUNCTION(BlueprintCallable, Category = "UW|SharedWorld")
	void ConnectToSharedState(const FString& EventID);

	/** Disconnect from shared state */
	UFUNCTION(BlueprintCallable, Category = "UW|SharedWorld")
	void DisconnectFromSharedState();

	/** Whether currently connected to the coordination server */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|SharedWorld")
	bool IsConnected() const { return ConnectionState == EUWSharedConnectionState::Connected; }

	/** Get current connection state */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|SharedWorld")
	EUWSharedConnectionState GetConnectionState() const { return ConnectionState; }

	/** Get the active event ID (empty if not connected) */
	UFUNCTION(BlueprintCallable, BlueprintPure, Category = "UW|SharedWorld")
	FString GetActiveEventID() const { return ActiveEventID; }

	// --- Shared State ---

	/** All shared actors currently replicated across instances */
	UPROPERTY(BlueprintReadOnly, Category = "UW|SharedWorld")
	TArray<FUWSharedActorState> SharedActors;

	/** Aggregate metrics from all instances (e.g. total kills, global health) */
	UPROPERTY(BlueprintReadOnly, Category = "UW|SharedWorld")
	TMap<FName, float> AggregateMetrics;

	/** Report a local metric value to be aggregated across instances */
	UFUNCTION(BlueprintCallable, Category = "UW|SharedWorld")
	void ReportLocalMetric(FName MetricName, float Value);

	// --- Events ---

	/** Fired when a shared metric is updated */
	UPROPERTY(BlueprintAssignable, Category = "UW|SharedWorld|Events")
	FUWSharedStateUpdated OnSharedStateUpdated;

	/** Fired when connection state changes */
	UPROPERTY(BlueprintAssignable, Category = "UW|SharedWorld|Events")
	FUWConnectionStateChanged OnConnectionStateChanged;

	/** Fired when shared actors are updated from the coordination server */
	UPROPERTY(BlueprintAssignable, Category = "UW|SharedWorld|Events")
	FUWSharedActorsUpdated OnSharedActorsUpdated;

protected:
	/** Current connection state */
	EUWSharedConnectionState ConnectionState = EUWSharedConnectionState::Disconnected;

	/** Event ID we are currently connected to */
	FString ActiveEventID;

	/** Local metrics reported by this instance */
	TMap<FName, float> LocalMetrics;

	/**
	 * Send a payload to the coordination server.
	 * Default implementation logs a warning — override in a subclass to provide actual transport.
	 */
	virtual void SendToCoordinationServer(const TArray<uint8>& Payload);

	/**
	 * Handle a payload received from the coordination server.
	 * Default implementation logs the receive — override in a subclass to parse and apply state.
	 */
	virtual void OnReceivedFromCoordinationServer(const TArray<uint8>& Payload);

private:
	/** Set connection state and broadcast change */
	void SetConnectionState(EUWSharedConnectionState NewState);
};
