// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWExtractionZone.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UUWInventoryComponent;
class UUWStashComponent;

UENUM(BlueprintType)
enum class EUWExtractionState : uint8
{
	/** Zone is available for extraction */
	Available,
	/** Zone is permanently closed (one-time use consumed) */
	Closed,
	/** Zone is disabled by signals or game logic */
	Disabled
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWExtractionDelegate, AUWExtractionZone*, Zone, APlayerController*, Player);

/**
 * UWExtractionZone - Timed extraction point for extraction shooter gameplay.
 * Players stand inside the zone for ExtractionTime seconds to safely extract
 * with their loot. Extraction can be contested by nearby enemies and
 * cancelled by leaving the zone.
 *
 * Signal system integration:
 *   "ExtractionStarted"   - A player entered and began extracting
 *   "ExtractionCompleted"  - A player successfully extracted
 *   "ExtractionCancelled"  - A player left or was contested
 *   "ExtractionZoneClosed" - One-time zone consumed
 *
 * Typical wiring:
 *   GameTimer(5min) --> ExtractionZone (activate extraction point mid-raid)
 *   ExtractionZone --> LogicGate (track how many players extracted)
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWExtractionZone : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWExtractionZone();

	// ========== Components ==========

	/** Trigger volume for extraction area */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> ExtractionTrigger;

	/** Optional visual representation */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> ZoneMesh;

	// ========== Settings ==========

	/** Time in seconds a player must stay in the zone to extract */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Extraction|Settings", meta = (ClampMin = "0.1"))
	float ExtractionTime = 10.0f;

	/** If true, extraction fails when enemies are within ContestRadius */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Extraction|Settings")
	bool bContested = false;

	/** Radius to check for enemies when bContested is true */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Extraction|Settings",
		meta = (EditCondition = "bContested", ClampMin = "0.0"))
	float ContestRadius = 500.0f;

	/** If true, zone closes permanently after first successful extraction */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Extraction|Settings")
	bool bOneTimeUse = false;

	/** If true, zone is active and accepting extractions */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Replicated, Category = "UW Extraction|Settings")
	bool bZoneActive = true;

	// ========== State ==========

	/** Current zone state */
	UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_ZoneState, Category = "UW Extraction|State")
	EUWExtractionState ZoneState = EUWExtractionState::Available;

	/** Get extraction progress for a specific player (0.0 to 1.0) */
	UFUNCTION(BlueprintPure, Category = "UW Extraction|State")
	float GetExtractionProgress(APlayerController* Player) const;

	/** Check if a player is currently extracting */
	UFUNCTION(BlueprintPure, Category = "UW Extraction|State")
	bool IsPlayerExtracting(APlayerController* Player) const;

	/** Get all players currently in the zone */
	UFUNCTION(BlueprintPure, Category = "UW Extraction|State")
	TArray<APlayerController*> GetPlayersInZone() const;

	/** Check if the zone is contested (enemies nearby) */
	UFUNCTION(BlueprintPure, Category = "UW Extraction|State")
	bool IsContested() const;

	// ========== Events ==========

	/** Called when a player starts extraction */
	UPROPERTY(BlueprintAssignable, Category = "UW Extraction|Events")
	FUWExtractionDelegate OnExtractionStarted;

	/** Called when a player successfully extracts */
	UPROPERTY(BlueprintAssignable, Category = "UW Extraction|Events")
	FUWExtractionDelegate OnExtractionCompleted;

	/** Called when a player's extraction is cancelled */
	UPROPERTY(BlueprintAssignable, Category = "UW Extraction|Events")
	FUWExtractionDelegate OnExtractionCancelled;

	// ========== Primitive Overrides ==========

	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event for extraction started */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Extraction|Events", meta = (DisplayName = "On Extraction Started"))
	void K2_OnExtractionStarted(APlayerController* Player);

	/** Blueprint event for extraction completed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Extraction|Events", meta = (DisplayName = "On Extraction Completed"))
	void K2_OnExtractionCompleted(APlayerController* Player);

	/** Blueprint event for extraction cancelled */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Extraction|Events", meta = (DisplayName = "On Extraction Cancelled"))
	void K2_OnExtractionCancelled(APlayerController* Player);

	/** Blueprint event for zone closed */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Extraction|Events", meta = (DisplayName = "On Zone Closed"))
	void K2_OnZoneClosed();

	UFUNCTION()
	void OnRep_ZoneState();

private:
	/** Per-player extraction progress (seconds accumulated) */
	TMap<TWeakObjectPtr<APlayerController>, float> ExtractionProgress;

	/** Players currently inside the trigger volume */
	TSet<TWeakObjectPtr<APlayerController>> PlayersInZone;

	/** Overlap callbacks */
	UFUNCTION()
	void OnOverlapBegin(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnOverlapEnd(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex);

	/** Get PlayerController from an overlapping actor (Pawn/Character) */
	APlayerController* GetPlayerControllerFromActor(AActor* Actor) const;

	/** Complete extraction for a player (transfer loot, remove from match) */
	void CompleteExtraction(APlayerController* Player);

	/** Cancel extraction for a player (reset progress) */
	void CancelExtraction(APlayerController* Player);

	/** Check if there are enemies within ContestRadius */
	bool CheckContested() const;

	/** Close the zone permanently */
	void CloseZone();

	/** Send a signal with player context */
	void SendExtractionSignal(FName SignalName, APlayerController* Player);
};
