// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "VehicleAdvanced/UWVehiclePhysicsTypes.h"
#include "UWVehicleSetupAsset.generated.h"

/**
 * Built-in vehicle preset.  Selects sensible defaults for engine, gearbox,
 * tire models, and wheel layout.  The data-asset can override anything.
 */
UENUM(BlueprintType)
enum class EUWVehiclePreset : uint8
{
	None        UMETA(DisplayName = "None (manual)"),
	Sport       UMETA(DisplayName = "Sport — balanced grip"),
	Drift       UMETA(DisplayName = "Drift — low rear lateral grip"),
	Offroad     UMETA(DisplayName = "Offroad — soft suspension, high travel"),
	Truck       UMETA(DisplayName = "Truck — heavy, low-RPM torque"),
	Hypercar    UMETA(DisplayName = "Hypercar — high power, very stiff")
};

/**
 * UUWVehicleSetupAsset — a primary data asset describing one vehicle.
 *
 * Set the Preset to populate sensible defaults, then tweak any field.
 * UUWAdvancedVehicleComponent::ApplySetupAsset copies these values into its
 * runtime state on BeginPlay.
 */
UCLASS(BlueprintType)
class UWGAMEPLAY_API UUWVehicleSetupAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UUWVehicleSetupAsset();

	/** Optional preset.  Call ApplyPreset() to bake into editable fields. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	EUWVehiclePreset Preset = EUWVehiclePreset::Sport;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Engine")
	FUWEngineConfig Engine;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Engine")
	FUWGearbox Gearbox;

	/** Per-wheel layout. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Wheels")
	TArray<FUWWheelSetup> Wheels;

	/** Total chassis mass in kg. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Chassis", meta = (ClampMin = "100.0"))
	float Mass = 1400.0f;

	/** Center of mass offset from body origin (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Chassis")
	FVector CenterOfMassOffset = FVector(0.0f, 0.0f, -20.0f);

	/** Linear air-drag coefficient (kg/s).  Applied as F = -k * v. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle|Chassis", meta = (ClampMin = "0.0"))
	float DragCoefficient = 5.0f;

	/** Repopulate Engine / Gearbox / Wheels from the selected preset. */
	UFUNCTION(BlueprintCallable, Category = "UW|Vehicle")
	void ApplyPreset();

#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

	virtual FPrimaryAssetId GetPrimaryAssetId() const override
	{
		return FPrimaryAssetId(TEXT("UWVehicle"), GetFName());
	}
};
