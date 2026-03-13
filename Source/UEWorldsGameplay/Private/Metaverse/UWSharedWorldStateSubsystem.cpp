// Copyright NALWorlds Team. All Rights Reserved.

#include "Metaverse/UWSharedWorldStateSubsystem.h"

void UUWSharedWorldStateSubsystem::ConnectToSharedState(const FString& EventID)
{
	if (EventID.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("UUWSharedWorldStateSubsystem::ConnectToSharedState — EventID is empty, aborting."));
		return;
	}

	// Disconnect from any existing session first
	if (ConnectionState != EUWSharedConnectionState::Disconnected)
	{
		DisconnectFromSharedState();
	}

	ActiveEventID = EventID;
	SetConnectionState(EUWSharedConnectionState::Connecting);

	UE_LOG(LogTemp, Warning, TEXT("UUWSharedWorldStateSubsystem: No coordination server transport configured — override SendToCoordinationServer in subclass. EventID: %s"), *EventID);

	// Stub: immediately transition to Connected since there is no real transport yet
	SetConnectionState(EUWSharedConnectionState::Connected);
}

void UUWSharedWorldStateSubsystem::DisconnectFromSharedState()
{
	if (ConnectionState == EUWSharedConnectionState::Disconnected)
	{
		return;
	}

	ActiveEventID.Empty();
	SharedActors.Empty();
	AggregateMetrics.Empty();
	LocalMetrics.Empty();

	SetConnectionState(EUWSharedConnectionState::Disconnected);
}

void UUWSharedWorldStateSubsystem::ReportLocalMetric(FName MetricName, float Value)
{
	LocalMetrics.Add(MetricName, Value);

	OnSharedStateUpdated.Broadcast(MetricName);
}

void UUWSharedWorldStateSubsystem::SendToCoordinationServer(const TArray<uint8>& Payload)
{
	UE_LOG(LogTemp, Warning, TEXT("UUWSharedWorldStateSubsystem::SendToCoordinationServer — No transport configured. Override this method in a subclass. Payload size: %d bytes"), Payload.Num());
}

void UUWSharedWorldStateSubsystem::OnReceivedFromCoordinationServer(const TArray<uint8>& Payload)
{
	UE_LOG(LogTemp, Log, TEXT("UUWSharedWorldStateSubsystem::OnReceivedFromCoordinationServer — Received %d bytes. No parser configured; override this method in a subclass."), Payload.Num());
}

void UUWSharedWorldStateSubsystem::SetConnectionState(EUWSharedConnectionState NewState)
{
	if (ConnectionState == NewState)
	{
		return;
	}

	ConnectionState = NewState;
	OnConnectionStateChanged.Broadcast(NewState);
}
