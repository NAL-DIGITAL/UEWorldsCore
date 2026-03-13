// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Network/UWNetworkOptimizationComponent.h"
#include "UWPickup.generated.h"

UENUM(BlueprintType)
enum class EUWPickupType : uint8
{
	/** Consumable item (health, ammo, etc) */
	Consumable,
	/** Key item (for doors, puzzles) */
	Key,
	/** Collectible (achievements, currency) */
	Collectible,
	/** Equipment (weapons, armor) */
	Equipment,
	/** Quest item */
	Quest,
	/** Custom type */
	Custom
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWPickupCollectedDelegate, AUWPickup*, Pickup, AActor*, Collector, int32, Amount);

/**
 * UWPickup - Collectible item primitive.
 * Can respawn, stack, and modify metrics when collected.
 */
UCLASS(Blueprintable)
class UEWORLDSGAMEPLAY_API AUWPickup : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWPickup();

	// ========== Components ==========

	/** Network optimization component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Network")
	TObjectPtr<UUWNetworkOptimizationComponent> NetworkOptimizationComponent;

	/** Root scene component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USceneComponent> PickupRoot;

	/** Visual mesh */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PickupMesh;

	/** Collision sphere for pickup detection */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<class USphereComponent> PickupCollision;

	// ========== Pickup Settings ==========

	/** Type of pickup */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Settings")
	EUWPickupType PickupType = EUWPickupType::Consumable;

	/** Unique item ID */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Settings")
	FName ItemID;

	/** Display name */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Settings")
	FText ItemDisplayName;

	/** Amount to give when collected */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Settings", meta = (ClampMin = "1"))
	int32 Amount = 1;

	/** If true, pickup only once per player */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Settings")
	bool bOneTimePerPlayer = false;

	// ========== Metric Modification ==========

	/** If true, modifies a metric when collected */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Metric")
	bool bModifyMetric = false;

	/** Metric to modify */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Metric", meta = (EditCondition = "bModifyMetric"))
	FName MetricKey;

	/** Value to add to metric */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Metric", meta = (EditCondition = "bModifyMetric"))
	float MetricValue = 1.0f;

	// ========== Respawn ==========

	/** If true, pickup respawns after being collected */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Respawn")
	bool bRespawns = true;

	/** Time before respawn */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Respawn", meta = (EditCondition = "bRespawns", ClampMin = "0.0"))
	float RespawnTime = 10.0f;

	/** Maximum respawn count (0 = unlimited) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Respawn", meta = (EditCondition = "bRespawns", ClampMin = "0"))
	int32 MaxRespawns = 0;

	// ========== Visual Effects ==========

	/** Rotation speed (degrees per second) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Visual")
	float RotationSpeed = 90.0f;

	/** Bob amplitude */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Visual")
	float BobAmplitude = 10.0f;

	/** Bob frequency */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Pickup|Visual")
	float BobFrequency = 2.0f;

	// ========== State ==========

	/** Is pickup currently available */
	UFUNCTION(BlueprintPure, Category = "UW Pickup|State")
	bool IsAvailable() const { return bIsAvailable; }

	/** Get time until respawn (0 if available) */
	UFUNCTION(BlueprintPure, Category = "UW Pickup|State")
	float GetRespawnTimeRemaining() const;

	// ========== Events ==========

	/** Called when pickup is collected */
	UPROPERTY(BlueprintAssignable, Category = "UW Pickup|Events")
	FUWPickupCollectedDelegate OnPickupCollected;

	// ========== Control ==========

	/** Try to collect this pickup */
	UFUNCTION(BlueprintCallable, Category = "UW Pickup|Control")
	bool Collect(AActor* Collector);

	/** Force respawn immediately */
	UFUNCTION(BlueprintCallable, Category = "UW Pickup|Control")
	void ForceRespawn();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** Blueprint event for collection */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Pickup|Events", meta = (ItemDisplayName = "On Collected"))
	void K2_OnCollected(AActor* Collector);

	/** Blueprint event for respawn */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Pickup|Events", meta = (ItemDisplayName = "On Respawned"))
	void K2_OnRespawned();

	/** Called when overlap begins */
	UFUNCTION()
	void OnPickupOverlapBegin(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:
	/** Is pickup currently available */
	bool bIsAvailable = true;

	/** Current respawn count */
	int32 CurrentRespawnCount = 0;

	/** Time when pickup was collected (for respawn) */
	float CollectedTime = 0.0f;

	/** Initial Z position (for bobbing) */
	float InitialZ = 0.0f;

	/** Players who have collected (for one-time pickups) */
	TSet<TWeakObjectPtr<AActor>> CollectedBy;

	/** Set availability and update visuals */
	void SetAvailable(bool bAvailable);

	/** Check if actor can collect */
	bool CanCollect(AActor* Collector) const;
};
