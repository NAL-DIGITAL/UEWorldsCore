// Copyright NALWorlds Team. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Primitives/UWPrimitive.h"
#include "UWLightController.generated.h"

class UPointLightComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FUWLightToggledDelegate, AUWLightController*, Light, bool, bNewState);

/**
 * UWLightController - Dynamic light with flicker and pulse effects.
 * Controllable via signal system for puzzles, atmosphere, and events.
 */
UCLASS(Blueprintable)
class UWOBJECTS_API AUWLightController : public AUWPrimitive
{
	GENERATED_BODY()

public:
	AUWLightController();

	// ========== Components ==========

	/** Point light component */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> PointLight;

	// ========== Settings ==========

	/** Light color */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LightController|Settings")
	FLinearColor LightColor = FLinearColor::White;

	/** Light intensity */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LightController|Settings", meta = (ClampMin = "0.0"))
	float Intensity = 5000.0f;

	/** Whether the light flickers */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LightController|Settings")
	bool bFlicker = false;

	/** Flicker frequency (flickers per second) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LightController|Settings", meta = (EditCondition = "bFlicker", ClampMin = "0.1"))
	float FlickerFrequency = 8.0f;

	/** Whether the light pulsates */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LightController|Settings")
	bool bPulsate = false;

	/** Pulse speed (cycles per second) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LightController|Settings", meta = (EditCondition = "bPulsate", ClampMin = "0.01"))
	float PulseSpeed = 1.0f;

	/** Light attenuation radius */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LightController|Settings", meta = (ClampMin = "10.0"))
	float Radius = 1000.0f;

	/** Minimum intensity ratio during flicker/pulse (0-1) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UW LightController|Settings", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinIntensityRatio = 0.2f;

	// ========== State ==========

	/** Whether the light is on */
	UPROPERTY(BlueprintReadOnly, Category = "UW LightController|State", ReplicatedUsing = OnRep_IsOn)
	bool bIsOn = true;

	/** Is the light on? */
	UFUNCTION(BlueprintPure, Category = "UW LightController|State")
	bool IsLightOn() const { return bIsOn; }

	// ========== Events ==========

	/** Called when light is toggled */
	UPROPERTY(BlueprintAssignable, Category = "UW LightController|Events")
	FUWLightToggledDelegate OnLightToggled;

	// ========== Control ==========

	/** Toggle light on/off */
	UFUNCTION(BlueprintCallable, Category = "UW LightController|Control")
	void ToggleLight();

	/** Set light state */
	UFUNCTION(BlueprintCallable, Category = "UW LightController|Control")
	void SetLightOn(bool bOn);

	/** Set light color at runtime */
	UFUNCTION(BlueprintCallable, Category = "UW LightController|Control")
	void SetLightColor(FLinearColor NewColor);

	/** Set light intensity at runtime */
	UFUNCTION(BlueprintCallable, Category = "UW LightController|Control")
	void SetIntensity(float NewIntensity);

	// ========== Primitive Overrides ==========
	virtual void ReceiveSignal(AUWPrimitive* Sender, FName SignalName, const FUWSignalPayload& Payload) override;
	virtual void Reset() override;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION(BlueprintImplementableEvent, Category = "UW LightController|Events", meta = (DisplayName = "On Light Toggled"))
	void K2_OnLightToggled(bool bNewState);

	UFUNCTION()
	void OnRep_IsOn();

private:
	/** Accumulated time for flicker/pulse effects */
	float EffectTime = 0.0f;

	/** Next flicker toggle time */
	float NextFlickerTime = 0.0f;

	/** Current flicker state (visible or not) */
	bool bFlickerVisible = true;

	/** Apply light settings to the component */
	void ApplyLightSettings();

	/** Update flicker effect */
	void UpdateFlicker(float DeltaTime);

	/** Update pulse effect */
	void UpdatePulse(float DeltaTime);
};
