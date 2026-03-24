// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWWorldEventZone.generated.h"

class USphereComponent;
class UUWWorldEventSubsystem;

/**
 * AUWWorldEventZone - Trigger volume that links a physical location to a world event.
 *
 * Place this actor in the level to:
 * - Visualize the event participation area (debug sphere).
 * - Auto-join players that enter the zone.
 * - Optionally auto-start the event when MinPlayers is reached.
 * - Bridge the signal system: receive "TriggerEvent" to start, send "OnEventStarted" / "OnEventCompleted".
 *
 * Server-authoritative: overlap and start logic only executes on authority.
 */
UCLASS(BlueprintType, Blueprintable)
class UWGAMEPLAY_API AUWWorldEventZone : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWWorldEventZone();

	// ========== Configuration ==========

	/** ID of the world event this zone manages. Must match a registered FUWWorldEventDefinition. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Zone")
	FName EventID;

	/** If true, players entering the overlap volume are automatically joined to the event. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Zone")
	bool bAutoJoinOnEnter = true;

	/** If true, the event will start automatically when enough players are inside. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Zone")
	bool bStartOnEnoughPlayers = false;

	// ========== Overlap Sphere ==========

	/** Sphere radius (UE units). Synced to the event definition's EventRadius on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW World Events|Zone", meta = (ClampMin = "100.0"))
	float ZoneRadius = 5000.0f;

	// ========== Blueprint Events ==========

	/** Fired when the linked event starts (from any trigger source). */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW World Events|Zone", meta = (DisplayName = "On Linked Event Started"))
	void K2_OnLinkedEventStarted();

	/** Fired when the linked event completes. */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW World Events|Zone", meta = (DisplayName = "On Linked Event Completed"))
	void K2_OnLinkedEventCompleted(bool bSuccess);

	// ========== Signal Interface ==========

	/** Override: ReceiveSignal — handles "TriggerEvent" to start the event. */
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Overlap begin — auto-join logic. */
	UFUNCTION()
	void OnZoneBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Overlap end — bookkeeping. */
	UFUNCTION()
	void OnZoneEndOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

private:
	/** Sphere collision component for overlap detection. */
	UPROPERTY(VisibleAnywhere, Category = "UW World Events|Zone")
	TObjectPtr<USphereComponent> ZoneSphere;

	/** Set of player controllers currently overlapping. */
	TSet<TWeakObjectPtr<APlayerController>> OverlappingPlayers;

	/** Cached subsystem pointer (resolved on BeginPlay). */
	UPROPERTY()
	TObjectPtr<UUWWorldEventSubsystem> CachedEventSubsystem;

	/** Resolve the world event subsystem. */
	UUWWorldEventSubsystem* GetEventSubsystem() const;

	/** Called by delegate when the linked event starts. */
	void HandleEventStarted(FName InEventID);

	/** Called by delegate when the linked event completes. */
	void HandleEventCompleted(FName InEventID, bool bSuccess);

	/** Try to start the event if enough players are present. */
	void TryStartEventIfReady();
};
