// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWSprinkler.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class AUWFarmPlot;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWSprinklerWateringDelegate, AUWSprinkler*, Sprinkler, int32, PlotsWatered);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWSprinklerWaterEmptyDelegate, AUWSprinkler*, Sprinkler);

/**
 * UWSprinkler - Auto-watering primitive for farming.
 *
 * Periodically waters all UWFarmPlot actors within its radius.
 * Can be toggled via signals and has an optional water capacity
 * that depletes over time and requires refilling.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWSprinkler : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWSprinkler();

	// ========== Components ==========

	/** Visual mesh for the sprinkler */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> SprinklerMesh;

	/** Sphere used for debug visualization of the water radius */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> WaterRadiusSphere;

	// ========== Settings ==========

	/** Radius within which farm plots are watered (unreal units) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Sprinkler", meta = (ClampMin = "10.0"))
	float WaterRadius = 500.0f;

	/** Amount of moisture applied to each plot per watering cycle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Sprinkler", meta = (ClampMin = "0.1"))
	float WaterAmount = 5.0f;

	/** Seconds between watering cycles */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Sprinkler", meta = (ClampMin = "0.5"))
	float WaterInterval = 10.0f;

	/**
	 * Total water capacity before refill is needed.
	 * 0 means infinite (never runs out).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Sprinkler", meta = (ClampMin = "0.0"))
	float WaterCapacity = 0.0f;

	/** Whether the sprinkler starts active on BeginPlay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Farming|Sprinkler")
	bool bStartActive = true;

	// ========== State ==========

	/** Whether the sprinkler is currently active */
	UPROPERTY(BlueprintReadOnly, Category = "UW Farming|Sprinkler", ReplicatedUsing = OnRep_Active)
	bool bActive = false;

	/** Current water remaining (only relevant when WaterCapacity > 0) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Farming|Sprinkler", Replicated)
	float CurrentWater = 0.0f;

	// ========== Getters ==========

	/** Is the sprinkler currently active and watering? */
	UFUNCTION(BlueprintPure, Category = "UW Farming|Sprinkler")
	bool IsSprinkling() const { return bActive; }

	/** Get the water remaining (0 if capacity is infinite) */
	UFUNCTION(BlueprintPure, Category = "UW Farming|Sprinkler")
	float GetWaterRemaining() const { return CurrentWater; }

	/** Get the water percentage remaining (1.0 if infinite) */
	UFUNCTION(BlueprintPure, Category = "UW Farming|Sprinkler")
	float GetWaterPercent() const;

	// ========== Control ==========

	/** Activate the sprinkler */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Sprinkler")
	void ActivateSprinkler();

	/** Deactivate the sprinkler */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Sprinkler")
	void DeactivateSprinkler();

	/** Toggle the sprinkler on/off */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Sprinkler")
	void ToggleSprinkler();

	/** Refill the water tank to full capacity */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Sprinkler")
	void Refill();

	/** Refill a specific amount of water */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Sprinkler")
	void RefillAmount(float Amount);

	// ========== Events ==========

	/** Fired each time the sprinkler completes a watering cycle */
	UPROPERTY(BlueprintAssignable, Category = "UW Farming|Sprinkler|Events")
	FUWSprinklerWateringDelegate OnWatering;

	/** Fired when the water tank is depleted */
	UPROPERTY(BlueprintAssignable, Category = "UW Farming|Sprinkler|Events")
	FUWSprinklerWaterEmptyDelegate OnWaterEmpty;

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Blueprint event when sprinkler activates a watering cycle */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Sprinkler|Events", meta = (DisplayName = "On Watering Cycle"))
	void K2_OnWateringCycle(int32 PlotsWatered);

	/** Blueprint event when water runs out */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Sprinkler|Events", meta = (DisplayName = "On Water Empty"))
	void K2_OnWaterEmpty();

	/** Blueprint event when sprinkler is toggled */
	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Sprinkler|Events", meta = (DisplayName = "On Sprinkler Toggled"))
	void K2_OnSprinklerToggled(bool bNewActive);

	UFUNCTION()
	void OnRep_Active();

private:
	/** Timer handle for the watering cycle */
	FTimerHandle WateringTimerHandle;

	/** Execute one watering cycle: find plots in radius and water them */
	void DoWateringCycle();

	/** Start the watering timer */
	void StartWateringTimer();

	/** Stop the watering timer */
	void StopWateringTimer();

	/** Find all UWFarmPlot actors within WaterRadius */
	TArray<AUWFarmPlot*> FindPlotsInRadius() const;
};
