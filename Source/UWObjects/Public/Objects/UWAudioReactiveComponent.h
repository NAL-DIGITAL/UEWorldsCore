// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Objects/UWAudioAnalyzer.h"
#include "UWAudioReactiveComponent.generated.h"

class UCurveFloat;
class ULightComponent;
class UMeshComponent;

/**
 * UWAudioReactiveComponent - Attach to any actor to make it react to audio.
 *
 * Reads level data from a connected AUWAudioAnalyzer each tick and applies
 * visual transformations: scale pulsing, location oscillation, rotation,
 * emissive material intensity, and light intensity modulation.
 *
 * The component uses smooth interpolation so all visual reactions
 * appear natural rather than jittery. An optional UCurveFloat response
 * curve remaps the 0-1 input for non-linear reactions (e.g., ease-in).
 */
UCLASS(ClassGroup = (UEWorlds), meta = (BlueprintSpawnableComponent, DisplayName = "Audio Reactive"))
class UWOBJECTS_API UUWAudioReactiveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UUWAudioReactiveComponent();

	// ========== Settings ==========

	/** The audio analyzer to listen to. Resolved on BeginPlay. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive")
	TSoftObjectPtr<AUWAudioAnalyzer> SourceAnalyzer;

	/** Which audio channel to react to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive")
	EUWAudioChannel ReactToChannel = EUWAudioChannel::Bass;

	/** Optional curve to remap the 0-1 input to a custom response (e.g., ease-in, stepped).
	 *  If null, the raw 0-1 value is used directly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive")
	TObjectPtr<UCurveFloat> ResponseCurve;

	/** Scale multiplier per axis. The actor's base scale is multiplied by
	 *  (1 + ScaleResponse * audioLevel). Set to (0,0,0) to disable scaling. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive|Transform")
	FVector ScaleResponse = FVector::ZeroVector;

	/** Location oscillation per axis in world units. The actor oscillates by
	 *  LocationResponse * audioLevel around its base position. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive|Transform")
	FVector LocationResponse = FVector::ZeroVector;

	/** Rotation per tick in degrees, scaled by audio level. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive|Transform")
	FRotator RotationResponse = FRotator::ZeroRotator;

	/** Emissive intensity multiplier. The emissive scalar parameter is set to
	 *  this value * audioLevel. 0 = no emissive change. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive|Visual", meta = (ClampMin = "0.0"))
	float EmissiveResponse = 0.0f;

	/** Name of the scalar material parameter to drive for emissive response */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive|Visual")
	FName EmissiveParameterName = FName(TEXT("EmissiveIntensity"));

	/** Light intensity multiplier. If the owner has a ULightComponent,
	 *  its intensity is modulated by this * audioLevel. 0 = no change. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive|Visual", meta = (ClampMin = "0.0"))
	float LightIntensityResponse = 0.0f;

	/** Interpolation speed for smooth visual transitions. Higher = snappier. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive", meta = (ClampMin = "0.1", ClampMax = "50.0"))
	float InterpolationSpeed = 10.0f;

	/** Whether this component is actively reacting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UW Audio|Reactive")
	bool bEnabled = true;

	// ========== Functions ==========

	/** Set the source analyzer at runtime */
	UFUNCTION(BlueprintCallable, Category = "UW Audio|Reactive")
	void SetSourceAnalyzer(AUWAudioAnalyzer* NewAnalyzer);

	/** Get the current audio-driven value after curve remapping (0-1) */
	UFUNCTION(BlueprintPure, Category = "UW Audio|Reactive")
	float GetCurrentReactiveValue() const { return CurrentReactiveValue; }

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	/** Resolved hard reference to the analyzer (from soft pointer) */
	UPROPERTY()
	TObjectPtr<AUWAudioAnalyzer> ResolvedAnalyzer;

	/** Cached light component on the owning actor */
	UPROPERTY()
	TObjectPtr<ULightComponent> CachedLight;

	/** Cached mesh component on the owning actor (for material parameter) */
	UPROPERTY()
	TObjectPtr<UMeshComponent> CachedMesh;

	/** Dynamic material instance created for emissive response */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> DynamicMaterial;

	/** Base transform of the owning actor, captured on BeginPlay */
	FVector BaseLocation = FVector::ZeroVector;
	FVector BaseScale = FVector::OneVector;

	/** Base light intensity, captured on BeginPlay */
	float BaseLightIntensity = 0.0f;

	/** Current smoothed reactive value (0-1) */
	float CurrentReactiveValue = 0.0f;

	/** Resolve the soft object pointer to a hard reference */
	void ResolveAnalyzer();

	/** Cache components from the owning actor */
	void CacheOwnerComponents();

	/** Apply all response transformations to the owning actor */
	void ApplyResponse(float DeltaTime, float AudioLevel);
};
