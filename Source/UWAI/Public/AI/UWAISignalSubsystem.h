// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UWNPCTypes.h"
#include "UWAISignalSubsystem.generated.h"

/** Native (non-dynamic) delegate for high-perf signal callbacks */
DECLARE_DELEGATE_OneParam(FUWAISignalCallback, const FUWAISignal&);

/** Blueprint-friendly multicast for signal events */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWOnAISignalBroadcast, const FUWAISignal&, Signal);

/**
 * UWAISignalSubsystem — NPC-to-NPC signal communication bus.
 *
 * Separate from the primitive Signal System (FUWSignalPayload).
 * Signals are spatial — only listeners within Radius receive them.
 * 9 signal types: ThreatDetected, CallForHelp, TargetDown, Retreat,
 * FormUp, ResourceFound, DangerArea, LeaderDown, BossPhaseChanged.
 *
 * Server-authoritative — signals are broadcast on the server only.
 */
UCLASS()
class UWAI_API UUWAISignalSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

	/** Broadcast signal to all listeners within radius */
	UFUNCTION(BlueprintCallable, Category = "UW|AI|Signal")
	void BroadcastSignal(const FUWAISignal& Signal);

	/** Register to receive specific signal types (native C++ delegate) */
	void RegisterListener(const FUWNPCHandle& NPCHandle,
	                      const FGameplayTagContainer& SignalTypes,
	                      AActor* OwnerActor,
	                      const FUWAISignalCallback& Callback);

	/** Unregister all listeners for this NPC */
	void UnregisterListener(const FUWNPCHandle& NPCHandle);

	/** Blueprint event fired on every signal broadcast (useful for debug/UI) */
	UPROPERTY(BlueprintAssignable, Category = "UW|AI|Signal")
	FUWOnAISignalBroadcast OnAISignalBroadcast;

private:
	struct FSignalListener
	{
		FUWNPCHandle NPCHandle;
		FGameplayTagContainer SignalTypes;
		FUWAISignalCallback Callback;
		TWeakObjectPtr<AActor> OwnerActor;
	};

	TArray<FSignalListener> Listeners;
};
