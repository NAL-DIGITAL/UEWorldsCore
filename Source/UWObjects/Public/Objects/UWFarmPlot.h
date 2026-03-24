// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "Interfaces/UWInteractable.h"
#include "Objects/UWFarmingTypes.h"
#include "UWFarmPlot.generated.h"

class UStaticMeshComponent;
class UBoxComponent;
class UUWCropDatabase;

// ========== Delegates ==========

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFarmPlotCropDelegate, AUWFarmPlot*, Plot, FName, CropID);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWFarmPlotGrowthDelegate, AUWFarmPlot*, Plot, int32, NewStage);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FUWFarmPlotHarvestDelegate, AUWFarmPlot*, Plot, FName, CropID, const TArray<FName>&, HarvestedItems);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FUWFarmPlotTilledDelegate, AUWFarmPlot*, Plot);

/**
 * UWFarmPlot - Soil plot primitive for farming and agriculture.
 *
 * Lifecycle: Empty → (Till) → Tilled → (Plant) → Planted → Growing → Harvestable → (Harvest) → Empty
 *                                                                         ↓ (no water)
 *                                                                      Withered → (Clear) → Empty
 *
 * Integrates with the signal system for automation (sprinklers, harvesters).
 * Season is settable via property or "SetSeason" signal for integration with UWCalendarSubsystem.
 * Implements IUWInteractable — interaction behavior depends on current crop state.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWFarmPlot : public AUWPrimitive, public IUWInteractable
{
	GENERATED_BODY()

public:
	AUWFarmPlot();

	// ========== Components ==========

	/** Visual mesh for the soil plot */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> PlotMesh;

	/** Interaction / overlap volume */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> InteractionBox;

	/** Mesh used to display the growing crop (swapped per growth stage) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> CropMesh;

	// ========== Settings ==========

	/** Size of the plot (X, Y) in unreal units */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Farming|Settings")
	FVector2D PlotSize = FVector2D(100.0f, 100.0f);

	/** Soil quality (0-1). Higher quality speeds up growth. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SoilQuality = 0.8f;

	/** Crop database asset to look up crop definitions */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Farming|Settings")
	TObjectPtr<UUWCropDatabase> CropDatabase;

	/** If true, plot starts already tilled */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Farming|Settings")
	bool bStartTilled = false;

	/** Default crop to auto-plant on BeginPlay (empty = none) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW Farming|Settings")
	FName DefaultCropID;

	// ========== Season ==========

	/**
	 * Current world season. Set this via Blueprint, signal ("SetSeason"), or
	 * bind to UWCalendarSubsystem::OnSeasonChanged externally.
	 * Values: 0=Any (no effect), 1=Spring, 2=Summer, 3=Autumn, 4=Winter
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Farming|Season")
	EUWSeasonPreference CurrentSeason = EUWSeasonPreference::Any;

	// ========== State (Replicated) ==========

	/** Whether the soil has been tilled and is ready for planting */
	UPROPERTY(BlueprintReadOnly, Category = "UW Farming|State", ReplicatedUsing = OnRep_IsTilled)
	bool bIsTilled = false;

	/** Current crop state */
	UPROPERTY(BlueprintReadOnly, Category = "UW Farming|State", ReplicatedUsing = OnRep_CropState)
	EUWCropState CurrentCropState = EUWCropState::Empty;

	/** Growth progress 0.0 (just planted) to 1.0 (fully grown) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Farming|State", Replicated)
	float GrowthProgress = 0.0f;

	/** Current moisture level (0-100) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Farming|State", Replicated)
	float MoistureLevel = 0.0f;

	/** Current visual growth stage index */
	UPROPERTY(BlueprintReadOnly, Category = "UW Farming|State", Replicated)
	int32 CurrentGrowthStage = 0;

	/** The crop definition currently planted (empty if no crop) */
	UPROPERTY(BlueprintReadOnly, Category = "UW Farming|State", Replicated)
	FUWCropDefinition PlantedCrop;

	// ========== Getters ==========

	/** Get the current crop state */
	UFUNCTION(BlueprintPure, Category = "UW Farming|State")
	EUWCropState GetCropState() const { return CurrentCropState; }

	/** Get the growth progress as a 0-1 float */
	UFUNCTION(BlueprintPure, Category = "UW Farming|State")
	float GetGrowthPercent() const { return GrowthProgress; }

	/** Get the current moisture level (0-100) */
	UFUNCTION(BlueprintPure, Category = "UW Farming|State")
	float GetMoistureLevel() const { return MoistureLevel; }

	/** Is the plot currently tilled? */
	UFUNCTION(BlueprintPure, Category = "UW Farming|State")
	bool IsTilled() const { return bIsTilled; }

	/** Does this plot have a living crop? */
	UFUNCTION(BlueprintPure, Category = "UW Farming|State")
	bool HasCrop() const;

	// ========== Actions ==========

	/**
	 * Till the soil, preparing it for planting.
	 * @param Farmer The actor performing the tilling.
	 * @return true if tilling succeeded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Actions")
	bool Till(AActor* Farmer);

	/**
	 * Plant a crop by CropID. Requires tilled + empty plot.
	 * @param CropID ID from the CropDatabase.
	 * @param Farmer The actor planting.
	 * @return true if planting succeeded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Actions")
	bool Plant(FName CropID, AActor* Farmer);

	/**
	 * Add water to this plot.
	 * @param Amount Moisture to add (clamped to 0-100 range).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Actions")
	void Water(float Amount);

	/**
	 * Harvest the mature crop.
	 * @param Farmer The actor harvesting.
	 * @return Array of item IDs harvested (may be empty if not harvestable).
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Actions")
	TArray<FName> Harvest(AActor* Farmer);

	/**
	 * Clear a withered or empty plot, resetting it to the tilled state.
	 * @param Farmer The actor clearing the plot.
	 * @return true if clearing succeeded.
	 */
	UFUNCTION(BlueprintCallable, Category = "UW Farming|Actions")
	bool ClearPlot(AActor* Farmer);

	// ========== Events ==========

	/** Fired when the plot is tilled */
	UPROPERTY(BlueprintAssignable, Category = "UW Farming|Events")
	FUWFarmPlotTilledDelegate OnTilled;

	/** Fired when a crop is planted */
	UPROPERTY(BlueprintAssignable, Category = "UW Farming|Events")
	FUWFarmPlotCropDelegate OnPlanted;

	/** Fired when the crop advances a growth stage */
	UPROPERTY(BlueprintAssignable, Category = "UW Farming|Events")
	FUWFarmPlotGrowthDelegate OnGrowthStageChanged;

	/** Fired when the crop becomes harvestable */
	UPROPERTY(BlueprintAssignable, Category = "UW Farming|Events")
	FUWFarmPlotCropDelegate OnHarvestable;

	/** Fired when a crop is harvested */
	UPROPERTY(BlueprintAssignable, Category = "UW Farming|Events")
	FUWFarmPlotHarvestDelegate OnHarvested;

	/** Fired when a crop withers */
	UPROPERTY(BlueprintAssignable, Category = "UW Farming|Events")
	FUWFarmPlotCropDelegate OnWithered;

	// ========== IUWInteractable ==========
	virtual bool CanInteract_Implementation(AActor* InInstigator) const override;
	virtual bool Interact_Implementation(AActor* InInstigator) override;
	virtual FText GetInteractionText_Implementation() const override;
	virtual int32 GetInteractionPriority_Implementation() const override { return 10; }

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ========== Blueprint Events ==========

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Events", meta = (DisplayName = "On Plot Tilled"))
	void K2_OnTilled(AActor* Farmer);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Events", meta = (DisplayName = "On Crop Planted"))
	void K2_OnPlanted(FName CropID);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Events", meta = (DisplayName = "On Growth Stage Changed"))
	void K2_OnGrowthStageChanged(int32 NewStage);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Events", meta = (DisplayName = "On Crop Harvestable"))
	void K2_OnHarvestable();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Events", meta = (DisplayName = "On Crop Harvested"))
	void K2_OnHarvested(AActor* Farmer, const TArray<FName>& Items);

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Events", meta = (DisplayName = "On Crop Withered"))
	void K2_OnWithered();

	UFUNCTION(BlueprintImplementableEvent, Category = "UW Farming|Events", meta = (DisplayName = "On Watered"))
	void K2_OnWatered(float NewMoisture);

	// ========== Replication Callbacks ==========

	UFUNCTION()
	void OnRep_CropState();

	UFUNCTION()
	void OnRep_IsTilled();

private:
	/** Accumulated time at zero moisture, tracked for wither logic */
	float ZeroMoistureTime = 0.0f;

	/** Update the crop mesh to match the current growth stage / state */
	void UpdateCropVisuals();

	/** Calculate the growth stage index from GrowthProgress */
	int32 CalculateGrowthStage() const;

	/** Get the effective growth rate (accounts for soil quality + season) */
	float GetEffectiveGrowthRate() const;

	/** Transition the crop to a new state, broadcasting signals and delegates */
	void SetCropState(EUWCropState NewState);

	/** Send a signal with the crop's CropID in payload */
	void SendCropSignal(FName SignalName);

	/** Check if the current season matches the crop's preferred season */
	bool IsPreferredSeason() const;
};
