// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWJobBoard.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UUWJobDefinition;
class AUWCharacter;

/**
 * AUWJobBoard — Interactive in-world board where players browse and accept
 * jobs.  Inherits AUWPrimitive so it participates in the signal system; signals
 * out cover the lifecycle of an application.
 *
 * Signal IN:  any signal (Activate / Toggle) opens the application UI for the
 *             interacting player by broadcasting UW.Job.Event.BoardOpened.
 *
 * Signal OUT: "OnJobAccepted"   — fired when the subsystem confirms acceptance
 *             "OnShiftStarted"  — fired by UWJobSubsystem callback bridge
 *             "OnShiftComplete" — fired by UWJobSubsystem callback bridge
 */
UCLASS(Blueprintable)
class UWGAMEPLAY_API AUWJobBoard : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWJobBoard();

	// ========== Components ==========

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BoardMesh;

	/** Trigger volume that drives interaction prompts. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> InteractionVolume;

	// ========== Configuration ==========

	/** Jobs offered by this board.  Soft-loaded so cold boards do not pay the
	 *  asset-loading cost until first interaction. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Board")
	TArray<TSoftObjectPtr<UUWJobDefinition>> AvailableJobs;

	/** UI prompt shown when a player approaches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Job|Board")
	FText InteractionPrompt;

	// ========== Interaction ==========

	/**
	 * Open the application UI for the interacting character.
	 *
	 * Server-authoritative: clients call locally, the call is auto-routed via
	 * RPC.  Broadcasts UW.Job.Event.BoardOpened on the message bus so any UI
	 * widget listening for the channel can pop up.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Job|Board")
	virtual void Interact(AUWCharacter* Character);

	// ========== Primitive Overrides ==========

	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION(Server, Reliable)
	void ServerInteract(AUWCharacter* Character);

	/** Internal — broadcasts BoardOpened message + OnJobAccepted signals later. */
	void BroadcastBoardOpened(AUWCharacter* Character);
};
